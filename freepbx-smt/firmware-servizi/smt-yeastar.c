/* Yeastar PnP and configuration download on the Samsung voice LAN. */
#define _DEFAULT_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <sys/wait.h>
#include <unistd.h>

#define SIP_LIMIT 4096
#define PROFILE_LIMIT (128 * 1024)
#define PROFILE_PORT 7778
#define CONTROL_PORT 17778
#define MANAGED_FD 3
#define SETTINGS "/configs/smt-admin-web/"
#define RUNTIME "/var/tmp/smt-admin"
#define REFRESH RUNTIME "/yeastar-refresh"
#define REPROVISION RUNTIME "/yeastar-reprovision"
#define REBOOT RUNTIME "/yeastar-reboot"
#define WORKER "/usr/share/smt-yeastar/start.sh"
#define PB_SETTINGS SETTINGS "yeastar-phonebook"
#define PB_CACHE SETTINGS "yeastar-phonebook.cache"
#define PB_INTERVAL 3600
#ifdef PROVISION_TRACE
#define TRACE(...) fprintf(stderr, __VA_ARGS__)
#else
#define TRACE(...) ((void)0)
#endif

static int format_address(struct in_addr address, char *out)
{
    unsigned long ip = ntohl(address.s_addr);
    if (!ip || (ip >> 24) == 127 || (ip >> 28) >= 14) return 0;
    return inet_ntop(AF_INET, &address, out, INET_ADDRSTRLEN) != NULL;
}

static unsigned wire_port(const struct sockaddr_in *address)
{
    const volatile unsigned char *port = (const unsigned char *)&address->sin_port;
    return (unsigned)port[0] * 256u + port[1];
}

static int request_header(const char *packet, const char *name, char *out, size_t size)
{
    size_t name_length = strlen(name);
    const char *line = strstr(packet, "\r\n");
    while (line && line[2] != '\r') {
        line += 2;
        const char *end = strstr(line, "\r\n");
        if (!end) break;
        if ((size_t)(end - line) > name_length && line[name_length] == ':' &&
            !strncasecmp(line, name, name_length)) {
            const char *value = line + name_length + 1;
            while (value < end && (*value == ' ' || *value == '\t')) ++value;
            const char *last = end;
            while (last > value && (last[-1] == ' ' || last[-1] == '\t')) --last;
            size_t length = last - value;
            if (!length || length >= size) return 0;
            memcpy(out, value, length);
            out[length] = '\0';
            return 1;
        }
        line = end;
    }
    return 0;
}

static int path_from_notify(const char *url, const char *host, const char *mac,
                            char *path, size_t size)
{
    char scheme[64];
    snprintf(scheme, sizeof(scheme), "http://%s:%d", host, PROFILE_PORT);
    if (strncmp(url, scheme, strlen(scheme))) return 0;
    url += strlen(scheme);
    const char *prefix = "/api/autoprovision/";
    if (strncmp(url, prefix, strlen(prefix))) return 0;
    size_t length = strcspn(url, "\r\n");
    if (length <= strlen(prefix) || length >= size) return 0;
    if (url[length + strspn(url + length, "\r\n")]) return 0;
    size_t used = 0;
    for (size_t i = 0; i < length;) {
        size_t placeholder = 0;
        if (!strncasecmp(url + i, "{mac}", 5)) placeholder = 5;
        else if (!strncasecmp(url + i, "$mac", 4)) placeholder = 4;
        if (placeholder) {
            if (used + 12 >= size) return 0;
            for (size_t j = 0; j < 12; ++j) path[used++] = tolower((unsigned char)mac[j]);
            i += placeholder;
        } else {
            unsigned char character = url[i++];
            if (!isalnum(character) && !strchr("/-_.", character)) return 0;
            if (used + 1 >= size) return 0;
            path[used++] = character;
        }
    }
    path[used] = '\0';
    return !strstr(path, "..");
}

static int local_interface(struct in_addr address, char *mac)
{
    FILE *interfaces = fopen("/proc/net/dev", "r");
    if (!interfaces) return 0;
    int fd = socket(AF_INET, SOCK_DGRAM, 0), found = 0;
    char line[256];
    while (fd >= 0 && !found && fgets(line, sizeof(line), interfaces)) {
        char *end = strchr(line, ':');
        if (!end) continue;
        *end = '\0';
        const char *name = line;
        while (*name == ' ' || *name == '\t') ++name;
        struct ifreq interface = {0};
        if (strlen(name) >= sizeof(interface.ifr_name)) continue;
        strcpy(interface.ifr_name, name);
        if (ioctl(fd, SIOCGIFADDR, &interface) ||
            ((struct sockaddr_in *)&interface.ifr_addr)->sin_addr.s_addr != address.s_addr ||
            ioctl(fd, SIOCGIFHWADDR, &interface) || interface.ifr_hwaddr.sa_family != 1)
            continue;
        const unsigned char *a = (const unsigned char *)interface.ifr_hwaddr.sa_data;
        if ((a[0] & 1) || !(a[0] | a[1] | a[2] | a[3] | a[4] | a[5])) continue;
        snprintf(mac, 13, "%02X%02X%02X%02X%02X%02X", a[0], a[1], a[2], a[3], a[4], a[5]);
        found = 1;
    }
    if (fd >= 0) close(fd);
    fclose(interfaces);
    return found;
}

static int acknowledgement(const char *packet, char *reply, size_t size)
{
    char via[256], from[160], to[160], call[96], cseq[48];
    if (!request_header(packet, "Via", via, sizeof(via)) ||
        !request_header(packet, "From", from, sizeof(from)) ||
        !request_header(packet, "To", to, sizeof(to)) ||
        !request_header(packet, "Call-ID", call, sizeof(call)) ||
        !request_header(packet, "CSeq", cseq, sizeof(cseq))) return 0;
    int count = snprintf(reply, size, "SIP/2.0 200 OK\r\nVia: %s\r\nFrom: %s\r\nTo: %s\r\n"
                         "Call-ID: %s\r\nCSeq: %s\r\nContent-Length: 0\r\n\r\n",
                         via, from, to, call, cseq);
    return count > 0 && (size_t)count < size ? count : 0;
}

static int read_setting(const char *path, const char *key, char *out, size_t capacity)
{
    FILE *file = fopen(path, "r");
    if (!file) return 0;
    char line[128];
    size_t length = strlen(key);
    int found = 0;
    while (fgets(line, sizeof(line), file)) {
        if (strncmp(line, key, length) || line[length] != '=') continue;
        char *value = line + length + 1;
        size_t used = strcspn(value, "\r\n");
        if (used && used < capacity) {
            memcpy(out, value, used);
            out[used] = '\0';
            found = 1;
        }
        break;
    }
    fclose(file);
    return found;
}

static int control_source(const struct sockaddr_in *peer)
{
    char observed[INET_ADDRSTRLEN], provisioned[INET_ADDRSTRLEN], configured[INET_ADDRSTRLEN], mode[12];
    return wire_port(peer) == PROFILE_PORT && format_address(peer->sin_addr, observed) &&
        read_setting(SETTINGS "yeastar-peer", "Server", provisioned, sizeof(provisioned)) &&
        !strcmp(observed, provisioned) &&
        (!read_setting(SETTINGS "yeastar.conf", "Server", configured, sizeof(configured)) ||
         !strcmp(observed, configured)) &&
        (!read_setting(SETTINGS "yeastar.conf", "Mode", mode, sizeof(mode)) || !strcmp(mode, "auto"));
}

static int queue_control(const char *queue, const char *receipt, const char *transaction)
{
    char previous[160];
    FILE *file = fopen(receipt, "r");
    if (file) {
        int duplicate = fgets(previous, sizeof(previous), file) && !strcmp(previous, transaction);
        fclose(file);
        if (duplicate) return 1;
    }
    int marker = open(queue, O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (marker < 0) return errno == EEXIST;
    close(marker);
    char stage[128];
    snprintf(stage, sizeof(stage), "%s.next", receipt);
    file = fopen(stage, "w");
    int saved = 0;
    if (file) {
        saved = fputs(transaction, file) >= 0 && !fflush(file) && !fsync(fileno(file));
        if (fclose(file)) saved = 0;
    }
    if (saved && !rename(stage, receipt)) return 1;
    unlink(stage);
    unlink(queue);
    return 0;
}

static int control_notify(int fd, const char *packet, struct sockaddr_in *peer)
{
    char event[64], call[96], sequence[48], reply[1024], transaction[160];
    if (strncmp(packet, "NOTIFY ", 7) || !request_header(packet, "Event", event, sizeof(event)) ||
        strncasecmp(event, "check-sync;", 11)) return 0;
    const char *parameter = event + 11 + strspn(event + 11, " \t");
    int reboot = !strcasecmp(parameter, "reboot=true");
    if ((!reboot && strcasecmp(parameter, "reboot=false")) || !control_source(peer) ||
        access("/var/up_cmd_exe", F_OK) == 0) return 1;
    if (!request_header(packet, "Call-ID", call, sizeof(call)) ||
        !request_header(packet, "CSeq", sequence, sizeof(sequence))) return 1;
    size_t digits = strspn(sequence, "0123456789");
    if (!digits || (sequence[digits] != ' ' && sequence[digits] != '\t') ||
        strcasecmp(sequence + digits + strspn(sequence + digits, " \t"), "NOTIFY")) return 1;
    int count = acknowledgement(packet, reply, sizeof(reply));
    if (!count) return 1;
    snprintf(transaction, sizeof(transaction), "%s %s", call, sequence);
    if (queue_control(reboot ? REBOOT : REPROVISION,
                      reboot ? SETTINGS "yeastar-reboot.last" : SETTINGS "yeastar-reprovision.last", transaction))
        sendto(fd, reply, count, 0, (struct sockaddr *)peer, sizeof(*peer));
    return 1;
}

static ssize_t receive_sip(int fd, char *packet, struct sockaddr_in *peer)
{
    struct iovec payload = {packet, SIP_LIMIT - 1};
    struct msghdr message = {0};
    memset(peer, 0, sizeof(*peer));
    message.msg_name = peer;
    message.msg_namelen = sizeof(*peer);
    message.msg_iov = &payload;
    message.msg_iovlen = 1;
    ssize_t length = recvmsg(fd, &message, 0);
    if (length <= 0) return length;
    if ((message.msg_flags & MSG_TRUNC) || message.msg_namelen < 8) return 0;
    packet[length] = '\0';
    return length;
}

static int provisioning_path(const char *expected, char *host, char *path, size_t size)
{
    int managed = getenv("SMT_YEASTAR_MANAGED") != NULL;
    int fd = managed ? MANAGED_FD : socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return 0;
    int success = 0;
    struct sockaddr_in group = {.sin_family = AF_INET, .sin_port = htons(5060)};
    inet_pton(AF_INET, "224.0.1.75", &group.sin_addr);
    struct sockaddr_in route = group, local = {0};
    if (*expected && inet_pton(AF_INET, expected, &route.sin_addr) != 1) goto done;
    socklen_t address_size = sizeof(local);
    int router = socket(AF_INET, SOCK_DGRAM, 0);
    if (router < 0) goto done;
    int routed = !connect(router, (struct sockaddr *)&route, sizeof(route)) &&
                 !getsockname(router, (struct sockaddr *)&local, &address_size);
    close(router);
    char ip[INET_ADDRSTRLEN], mac[13];
    if (!routed || !format_address(local.sin_addr, ip) || !local_interface(local.sin_addr, mac)) {
        TRACE("Interface detection failed (route=%d, errno=%d)\n", routed, errno);
        goto done;
    }

    local.sin_port = 0;
    const unsigned char hops = 1;
    const struct timeval timeout = {2, 0};
    struct sockaddr_in bound = {0};
    if ((!managed && bind(fd, (struct sockaddr *)&local, sizeof(local))) ||
        getsockname(fd, (struct sockaddr *)&bound, &address_size) ||
        setsockopt(fd, IPPROTO_IP, IP_MULTICAST_IF, &local.sin_addr, sizeof(local.sin_addr)) ||
        setsockopt(fd, IPPROTO_IP, IP_MULTICAST_TTL, &hops, sizeof(hops)) ||
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout))) {
        TRACE("UDP configuration failed (errno=%d)\n", errno);
        goto done;
    }

    unsigned char random[12];
    int entropy = open("/dev/urandom", O_RDONLY);
    if (entropy < 0) goto done;
    ssize_t received = read(entropy, random, sizeof(random));
    close(entropy);
    if (received != sizeof(random)) goto done;
    char id[25], call[64], address[64], packet[SIP_LIMIT];
    for (size_t i = 0; i < sizeof(random); ++i) snprintf(id + i * 2, 3, "%02x", random[i]);
    snprintf(call, sizeof(call), "%s@%s", id, ip);
    snprintf(address, sizeof(address), "sip:MAC%%3a%s@224.0.1.75", mac);
    int port = (int)wire_port(&bound);
    int count = snprintf(packet, sizeof(packet),
        "SUBSCRIBE %s SIP/2.0\r\nVia: SIP/2.0/UDP %s:%d;branch=z9hG4bK%.12s;rport\r\n"
        "From: <%s>;tag=%s\r\nTo: <%s>\r\nCall-ID: %s\r\nCSeq: 1 SUBSCRIBE\r\n"
        "Max-Forwards: 1\r\nEvent: ua-profile;profile-type=\"device\";vendor=\"Snom\";model=\"snomD785\";version=\"10.1.73.16\"\r\n"
        "Expires: 0\r\nAccept: application/url\r\nContact: <sip:%s:%d>\r\n"
        "User-Agent: snomD785/10.1.73.16\r\nContent-Length: 0\r\n\r\n",
        address, ip, port, id, address, id + 12, address, call, ip, port);
    if (count <= 0 || (size_t)count >= sizeof(packet) ||
        sendto(fd, packet, count, 0, (struct sockaddr *)&group, sizeof(group)) != count) {
        TRACE("SUBSCRIBE send failed (errno=%d)\n", errno);
        goto done;
    }
    TRACE("SUBSCRIBE sent from %s\n", ip);

    for (int attempt = 0; attempt < 8; ++attempt) {
        struct sockaddr_in peer;
        ssize_t length = receive_sip(fd, packet, &peer);
        if (length < 0) { TRACE("No PnP reply (errno=%d)\n", errno); break; }
        if (!length || (managed && control_notify(fd, packet, &peer))) continue;
#ifdef PROVISION_TRACE
        volatile const unsigned char *raw = (const unsigned char *)&peer;
        TRACE("Peer name len=%u bytes=%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x NOTIFY=%d\n",
              (unsigned)sizeof(peer), raw[0], raw[1], raw[2], raw[3], raw[4], raw[5],
              raw[6], raw[7], !strncmp(packet, "NOTIFY ", 7));
#endif
        char response_call[64], event[160], response_ip[INET_ADDRSTRLEN];
        const char *body = strstr(packet, "\r\n\r\n");
        unsigned peer_port = wire_port(&peer);
        if (!body || strncmp(packet, "NOTIFY ", 7) ||
            (peer_port != 5060 && peer_port != PROFILE_PORT) ||
            !request_header(packet, "Call-ID", response_call, sizeof(response_call)) ||
            strcmp(response_call, call) || !request_header(packet, "Event", event, sizeof(event)) ||
            strncmp(event, "ua-profile", 10) || !format_address(peer.sin_addr, response_ip) ||
            (*expected && strcmp(expected, response_ip))) {
            TRACE("PnP message skipped (bytes=%ld, port=%u)\n", (long)length, peer_port);
            continue;
        }
        char reply[1024];
        int reply_size = acknowledgement(packet, reply, sizeof(reply));
        if (reply_size) sendto(fd, reply, reply_size, 0, (struct sockaddr *)&peer, sizeof(peer));
        if (!path_from_notify(body + 4, response_ip, mac, path, size)) {
            TRACE("Unexpected provisioning URL origin or format\n");
            continue;
        }
        strcpy(host, response_ip);
        success = 1;
        break;
    }
done:
    if (!managed) close(fd);
    return success;
}

static int download(const char *host, const char *path, const char *file)
{
    struct sockaddr_in server = {.sin_family = AF_INET, .sin_port = htons(PROFILE_PORT)};
    if (inet_pton(AF_INET, host, &server.sin_addr) != 1) return 0;
    int fd = socket(AF_INET, SOCK_STREAM, 0), success = 0;
    if (fd < 0) return 0;
    const struct timeval timeout = {4, 0};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) ||
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) ||
        connect(fd, (struct sockaddr *)&server, sizeof(server))) goto done;
    char request[1024];
    int size = snprintf(request, sizeof(request), "GET %s HTTP/1.0\r\nHost: %s:%d\r\n"
                        "User-Agent: snomD785/10.1.73.16\r\nAccept: application/xml,*/*\r\n"
                        "Connection: close\r\n\r\n", path, host, PROFILE_PORT);
    if (size <= 0 || (size_t)size >= sizeof(request) ||
        send(fd, request, size, MSG_NOSIGNAL) != size) goto done;
    static char response[PROFILE_LIMIT + 1];
    size_t total = 0;
    while (total < PROFILE_LIMIT) {
        ssize_t count = read(fd, response + total, PROFILE_LIMIT - total);
        if (count < 0) goto done;
        if (!count) break;
        total += count;
    }
    if (total == PROFILE_LIMIT || memchr(response, '\0', total)) goto done;
    response[total] = '\0';
    char *body = strstr(response, "\r\n\r\n");
    int code;
    char length[32];
    if (!body || sscanf(response, "HTTP/1.%*d %d", &code) != 1 || code != 200) goto done;
    size_t body_size = total - (body + 4 - response);
    if (!body_size ||
        (request_header(response, "Content-Length", length, sizeof(length)) &&
         strtoul(length, NULL, 10) != body_size)) goto done;
    FILE *out = fopen(file, "wb");
    if (!out) goto done;
    success = fwrite(body + 4, 1, body_size, out) == body_size;
    if (fclose(out)) success = 0;
    if (!success) unlink(file);
done:
    close(fd);
    return success;
}

/* ---- Yeastar phonebook -> Samsung system phonebook ---------------------- */
/* The Samsung UI reads /var/tmp/sys_pbook.conf (PBOOK_CONF) through callmgr:
 * [Info] Count/Charset, then [Contact_001].. with Index, Name, Num. callmgr
 * reloads it when provision reports a PHONEBOOK profile update on the CM port. */
#define PB_FILE "/var/tmp/sys_pbook.conf"
#define PB_NOTIFIED RUNTIME "/yeastar-phonebook-loaded"
#define PB_MAX 100
#define PB_NAME 32
#define PB_NUMBER 33
#define PB_RESPONSE (512 * 1024)

struct pb_contact {
    char name[PB_NAME];
    char number[PB_NUMBER];
};

static struct pb_contact pb_book[PB_MAX];
static int pb_count, pb_offered, pb_italian;
static char pb_error[64];
static unsigned char pb_data[PB_RESPONSE + 1];

static int pb_fail(const char *reason, int code)
{
    if (code >= 0) snprintf(pb_error, sizeof(pb_error), "%s %d", reason, code);
    else snprintf(pb_error, sizeof(pb_error), "%s", reason);
    return 0;
}

static int pb_value(const char *path, const char *key, char *out, size_t capacity)
{
    FILE *file = fopen(path, "r");
    if (!file) return 0;
    char line[640];
    size_t length = strlen(key);
    int found = 0;
    out[0] = '\0';
    while (fgets(line, sizeof(line), file)) {
        if (strncmp(line, key, length) || line[length] != '=') continue;
        char *value = line + length + 1;
        size_t used = strcspn(value, "\r\n");
        if (used < capacity) {
            memcpy(out, value, used);
            out[used] = '\0';
            found = 1;
        }
        break;
    }
    fclose(file);
    return found;
}

/* Keep dialable characters only; separators are dropped, letters reject. */
static int pb_number(const char *in, size_t length, char *out)
{
    size_t used = 0;
    for (size_t i = 0; i < length; i++) {
        unsigned char c = in[i];
        if (isdigit(c) || c == '*' || c == '#' || (c == '+' && !used)) {
            if (used + 1 >= PB_NUMBER) return 0;
            out[used++] = c;
        } else if (c != ' ' && c != '-' && c != '.' && c != '(' && c != ')' && c != '/') {
            return 0;
        }
    }
    out[used] = '\0';
    return used > 0;
}

/* Single line, collapsed blanks, at most `limit` bytes on a UTF-8 boundary. */
static void pb_text(const char *in, size_t length, char *out, size_t limit)
{
    size_t used = 0, i = 0;
    int blank = 1;
    for (; i < length; i++) {
        unsigned char c = in[i];
        if (c < 32 || c == 127 || c == ' ') {
            if (!blank && used < limit) { out[used++] = ' '; blank = 1; }
            continue;
        }
        if (used == limit) break;
        out[used++] = c;
        blank = 0;
    }
    if (i < length && ((unsigned char)in[i] & 0xc0) == 0x80) {
        while (used && ((unsigned char)out[used - 1] & 0xc0) == 0x80) used--;
        if (used && (unsigned char)out[used - 1] >= 0xc0) used--;
    }
    while (used && out[used - 1] == ' ') used--;
    out[used] = '\0';
}

static void pb_add(const char *name, const char *raw_number, size_t number_length, int extra)
{
    char number[PB_NUMBER];
    if (!pb_number(raw_number, number_length, number)) return;
    for (int i = 0; i < pb_count; i++)
        if (!strcmp(pb_book[i].number, number)) return;
    pb_offered++;
    if (pb_count == PB_MAX) return;
    struct pb_contact *entry = &pb_book[pb_count++];
    char suffix[16] = "";
    if (extra == 1) snprintf(suffix, sizeof(suffix), " %s", pb_italian ? "cell" : "mobile");
    else if (extra == 2) snprintf(suffix, sizeof(suffix), " %s", pb_italian ? "casa" : "home");
    else if (extra > 2) snprintf(suffix, sizeof(suffix), " %d", extra - 1);
    size_t room = PB_NAME - 1 - strlen(suffix);
    pb_text(name, strlen(name), entry->name, room);
    if (!entry->name[0]) pb_text(number, strlen(number), entry->name, room);
    strcat(entry->name, suffix);
    strcpy(entry->number, number);
}

/* -------- minimal LDAPv3 (simple bind + one subtree search, no TLS) -------- */
struct ber {
    unsigned char data[1024];
    size_t used;
    int overflow;
};

static void ber_raw(struct ber *b, const void *data, size_t length)
{
    if (b->used + length > sizeof(b->data)) { b->overflow = 1; return; }
    memcpy(b->data + b->used, data, length);
    b->used += length;
}

static void ber_tlv(struct ber *b, unsigned char tag, const void *data, size_t length)
{
    unsigned char head[4] = {tag};
    size_t size = 2;
    if (length < 128) head[1] = length;
    else if (length < 256) { head[1] = 0x81; head[2] = length; size = 3; }
    else { head[1] = 0x82; head[2] = length >> 8; head[3] = length; size = 4; }
    ber_raw(b, head, size);
    ber_raw(b, data, length);
}

static void ber_int(struct ber *b, unsigned char tag, unsigned value)
{
    unsigned char bytes[3] = {value >> 16, value >> 8, value};
    size_t skip = 0;
    while (skip < 2 && !bytes[skip] && !(bytes[skip + 1] & 0x80)) skip++;
    ber_tlv(b, tag, bytes + skip, 3 - skip);
}

static void ber_string(struct ber *b, unsigned char tag, const char *text)
{
    ber_tlv(b, tag, text, strlen(text));
}

static int ber_message(struct ber *out, unsigned id, const struct ber *operation)
{
    struct ber body = {0};
    ber_int(&body, 0x02, id);
    ber_raw(&body, operation->data, operation->used);
    ber_tlv(out, 0x30, body.data, body.used);
    return !body.overflow && !out->overflow;
}

/* Reads one tag/length header; *value points at the contents. */
static int ber_next(const unsigned char **cursor, const unsigned char *end, unsigned char *tag,
                    const unsigned char **value, size_t *length)
{
    const unsigned char *p = *cursor;
    if (end - p < 2) return 0;
    *tag = *p++;
    size_t size = *p++;
    if (size & 0x80) {
        int count = size & 0x7f;
        if (count < 1 || count > 3 || end - p < count) return 0;
        size = 0;
        while (count--) size = (size << 8) | *p++;
    }
    if ((size_t)(end - p) < size) return 0;
    *value = p;
    *length = size;
    *cursor = p + size;
    return 1;
}

static int ber_number(const unsigned char *value, size_t length)
{
    int result = 0;
    for (size_t i = 0; i < length && i < 4; i++) result = (result << 8) | value[i];
    return result;
}

static int pb_send(int fd, const struct ber *b)
{
    return send(fd, b->data, b->used, MSG_NOSIGNAL) == (ssize_t)b->used;
}

/* Collects whole LDAP messages until the one with the wanted tag arrives. */
static int pb_receive(int fd, size_t *total, unsigned char wanted)
{
    for (;;) {
        const unsigned char *cursor = pb_data, *end = pb_data + *total, *value;
        unsigned char tag;
        size_t length;
        while (ber_next(&cursor, end, &tag, &value, &length)) {
            const unsigned char *inner = value, *stop = value + length, *field;
            if (tag != 0x30 || !ber_next(&inner, stop, &tag, &field, &length) || tag != 0x02 ||
                !ber_next(&inner, stop, &tag, &field, &length)) return pb_fail("ldap-response", -1);
            if (tag == wanted) return 1;
        }
        if (*total >= PB_RESPONSE) return pb_fail("ldap-too-large", -1);
        ssize_t count = read(fd, pb_data + *total, PB_RESPONSE - *total);
        if (count <= 0) return pb_fail("ldap-response", -1);
        *total += count;
    }
}

/* Result code of the message carrying `wanted` (BindResponse / SearchDone). */
static int pb_result(size_t total, unsigned char wanted)
{
    const unsigned char *cursor = pb_data, *end = pb_data + total, *value, *field;
    unsigned char tag;
    size_t length;
    while (ber_next(&cursor, end, &tag, &value, &length)) {
        const unsigned char *inner = value, *stop = value + length;
        ber_next(&inner, stop, &tag, &field, &length);
        if (!ber_next(&inner, stop, &tag, &field, &length) || tag != wanted) continue;
        inner = field;
        stop = field + length;
        if (ber_next(&inner, stop, &tag, &field, &length) && tag == 0x0a)
            return ber_number(field, length);
    }
    return -1;
}

static int pb_ci_contains(const unsigned char *text, size_t length, const char *needle)
{
    size_t n = strlen(needle);
    for (size_t i = 0; i + n <= length; i++)
        if (!strncasecmp((const char *)text + i, needle, n)) return 1;
    return 0;
}

static int pb_attribute_is(const unsigned char *type, size_t length, const char *name)
{
    return strlen(name) == length && !strncasecmp((const char *)type, name, length);
}

/* Adds the entries of one directory branch (pass 0: extensions first). */
static void pb_entries(size_t total, int pass)
{
    static const char *numbers[] = {"telephoneNumber", "mobile", "homePhone", "telephoneNumber2"};
    const unsigned char *cursor = pb_data, *end = pb_data + total, *value, *field;
    unsigned char tag;
    size_t length;
    while (ber_next(&cursor, end, &tag, &value, &length)) {
        const unsigned char *inner = value, *stop = value + length;
        ber_next(&inner, stop, &tag, &field, &length);
        if (!ber_next(&inner, stop, &tag, &field, &length) || tag != 0x64) continue;
        const unsigned char *entry = field, *entry_end = field + length, *dn, *attributes;
        size_t dn_length, attributes_length;
        if (!ber_next(&entry, entry_end, &tag, &dn, &dn_length) || tag != 0x04 ||
            !ber_next(&entry, entry_end, &tag, &attributes, &attributes_length) || tag != 0x30) continue;
        if (pb_ci_contains(dn, dn_length, "ou=extensions") != !pass) continue;
        char display[128] = "", given[96] = "", family[96] = "", common[96] = "";
        const unsigned char *found[4][4] = {{0}};
        size_t found_length[4][4] = {{0}};
        const unsigned char *walk = attributes, *walk_end = attributes + attributes_length;
        const unsigned char *pair, *type, *set;
        size_t pair_length, type_length, set_length;
        while (ber_next(&walk, walk_end, &tag, &pair, &pair_length)) {
            const unsigned char *p = pair, *pe = pair + pair_length;
            if (!ber_next(&p, pe, &tag, &type, &type_length) ||
                !ber_next(&p, pe, &tag, &set, &set_length)) continue;
            const unsigned char *v = set, *ve = set + set_length, *text;
            size_t text_length;
            int slot = 0;
            while (ber_next(&v, ve, &tag, &text, &text_length) && slot < 4) {
                char *target = NULL;
                size_t room = 0;
                if (pb_attribute_is(type, type_length, "displayName")) target = display, room = sizeof(display);
                else if (pb_attribute_is(type, type_length, "givenName")) target = given, room = sizeof(given);
                else if (pb_attribute_is(type, type_length, "sn")) target = family, room = sizeof(family);
                else if (pb_attribute_is(type, type_length, "cn")) target = common, room = sizeof(common);
                if (target) {
                    if (!target[0]) pb_text((const char *)text, text_length, target, room - 1);
                    break;
                }
                for (int k = 0; k < 4; k++)
                    if (pb_attribute_is(type, type_length, numbers[k])) {
                        found[k][slot] = text;
                        found_length[k][slot] = text_length;
                    }
                slot++;
            }
        }
        char name[256];
        if (display[0]) snprintf(name, sizeof(name), "%s", display);
        else if (given[0] || family[0]) snprintf(name, sizeof(name), "%s %s", given, family);
        else snprintf(name, sizeof(name), "%s", common);
        int index = 0;
        for (int k = 0; k < 4; k++)
            for (int slot = 0; slot < 4; slot++)
                if (found[k][slot]) {
                    pb_add(name, (const char *)found[k][slot], found_length[k][slot],
                           !index ? 0 : (k == 1 ? 1 : k == 2 ? 2 : index + 1));
                    index++;
                }
    }
}

static int pb_connect(const char *host, unsigned port)
{
    struct sockaddr_in server = {.sin_family = AF_INET, .sin_port = htons(port)};
    if (!port || port > 65535 || inet_pton(AF_INET, host, &server.sin_addr) != 1) return -1;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    const struct timeval timeout = {6, 0};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) ||
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) ||
        connect(fd, (struct sockaddr *)&server, sizeof(server))) {
        close(fd);
        return -1;
    }
    return fd;
}

static int pb_ldap(const char *settings)
{
    char host[64], port[8], base[256], user[256], password[160], tls[8];
    if (!pb_value(settings, "LdapServer", host, sizeof(host)) || !host[0]) return 1;
    pb_value(settings, "LdapPort", port, sizeof(port));
    pb_value(settings, "LdapBase", base, sizeof(base));
    pb_value(settings, "LdapUser", user, sizeof(user));
    pb_value(settings, "LdapPassword", password, sizeof(password));
    pb_value(settings, "LdapTls", tls, sizeof(tls));
    if (!strcmp(tls, "on")) return pb_fail("ldap-tls", -1);
    if (!base[0]) return pb_fail("ldap-base", -1);
    int fd = pb_connect(host, port[0] ? (unsigned)strtoul(port, NULL, 10) : 389);
    if (fd < 0) return pb_fail("ldap-connect", -1);
    struct ber operation = {0}, message = {0}, credentials = {0};
    ber_int(&credentials, 0x02, 3);
    ber_string(&credentials, 0x04, user);
    ber_string(&credentials, 0x80, password);
    ber_tlv(&operation, 0x60, credentials.data, credentials.used);
    size_t total = 0;
    int ok = 0, code;
    if (!ber_message(&message, 1, &operation) || !pb_send(fd, &message)) { pb_fail("ldap-connect", -1); goto done; }
    if (!pb_receive(fd, &total, 0x61)) goto done;
    if ((code = pb_result(total, 0x61)) != 0) { pb_fail("ldap-bind", code); goto done; }

    struct ber filter = {0}, any = {0}, wanted = {0}, search = {0};
    static const char *present[] = {"telephoneNumber", "mobile", "homePhone", "telephoneNumber2"};
    static const char *attributes[] = {"displayName", "cn", "givenName", "sn", "telephoneNumber",
                                       "mobile", "homePhone", "telephoneNumber2"};
    for (size_t i = 0; i < sizeof(present) / sizeof(*present); i++) ber_string(&any, 0x87, present[i]);
    ber_tlv(&filter, 0xa1, any.data, any.used);
    for (size_t i = 0; i < sizeof(attributes) / sizeof(*attributes); i++) ber_string(&wanted, 0x04, attributes[i]);
    ber_string(&search, 0x04, base);
    ber_int(&search, 0x0a, 2);              /* wholeSubtree */
    ber_int(&search, 0x0a, 0);              /* neverDerefAliases */
    ber_int(&search, 0x02, 1000);           /* sizeLimit */
    ber_int(&search, 0x02, 15);             /* timeLimit */
    ber_raw(&search, "\x01\x01\x00", 3);    /* typesOnly FALSE */
    ber_raw(&search, filter.data, filter.used);
    ber_tlv(&search, 0x30, wanted.data, wanted.used);
    memset(&operation, 0, sizeof(operation));
    memset(&message, 0, sizeof(message));
    ber_tlv(&operation, 0x63, search.data, search.used);
    if (filter.overflow || wanted.overflow || search.overflow ||
        !ber_message(&message, 2, &operation) || !pb_send(fd, &message)) { pb_fail("ldap-search", -1); goto done; }
    total = 0;
    if (!pb_receive(fd, &total, 0x65)) goto done;
    code = pb_result(total, 0x65);
    if (code != 0 && code != 4) { pb_fail("ldap-search", code); goto done; }
    pb_entries(total, 0);
    pb_entries(total, 1);
    ok = 1;
    send(fd, "\x30\x05\x02\x01\x03\x42\x00", 7, MSG_NOSIGNAL);
done:
    close(fd);
    return ok;
}

/* -------- Snom tbook XML (Yeastar personal/company phonebook URLs) -------- */
static size_t pb_decode(const char *in, size_t length, char *out, size_t capacity)
{
    static const struct { const char *name; char value; } named[] = {
        {"amp;", '&'}, {"lt;", '<'}, {"gt;", '>'}, {"quot;", '"'}, {"apos;", '\''}};
    size_t used = 0;
    for (size_t i = 0; i < length && used + 4 < capacity; i++) {
        if (in[i] != '&') { out[used++] = in[i]; continue; }
        int done = 0;
        for (size_t k = 0; k < 5 && !done; k++) {
            size_t n = strlen(named[k].name);
            if (i + 1 + n <= length && !strncmp(in + i + 1, named[k].name, n)) {
                out[used++] = named[k].value;
                i += n;
                done = 1;
            }
        }
        if (!done && i + 2 < length && in[i + 1] == '#') {
            char *stop;
            int hex = in[i + 2] == 'x' || in[i + 2] == 'X';
            unsigned long code = strtoul(in + i + 2 + hex, &stop, hex ? 16 : 10);
            if (stop < in + length && *stop == ';' && code && code < 0x110000) {
                if (code < 0x80) out[used++] = code;
                else if (code < 0x800) { out[used++] = 0xc0 | code >> 6; out[used++] = 0x80 | (code & 0x3f); }
                else if (code < 0x10000) { out[used++] = 0xe0 | code >> 12; out[used++] = 0x80 | ((code >> 6) & 0x3f); out[used++] = 0x80 | (code & 0x3f); }
                else { out[used++] = 0xf0 | code >> 18; out[used++] = 0x80 | ((code >> 12) & 0x3f); out[used++] = 0x80 | ((code >> 6) & 0x3f); out[used++] = 0x80 | (code & 0x3f); }
                i = stop - in;
                done = 1;
            }
        }
        if (!done) out[used++] = '&';
    }
    out[used] = '\0';
    return used;
}

static void pb_element(const char *block, const char *end, const char *name, char *out, size_t capacity)
{
    char open[32], close_tag[32];
    snprintf(open, sizeof(open), "<%s>", name);
    snprintf(close_tag, sizeof(close_tag), "</%s>", name);
    out[0] = '\0';
    const char *start = strstr(block, open);
    if (!start || start >= end) return;
    start += strlen(open);
    const char *stop = strstr(start, close_tag);
    if (!stop || stop > end) return;
    char decoded[256];
    size_t length = pb_decode(start, stop - start, decoded, sizeof(decoded));
    pb_text(decoded, length, out, capacity - 1);
}

static void pb_attribute(const char *tag, const char *end, const char *name, char *out, size_t capacity)
{
    char key[24];
    snprintf(key, sizeof(key), " %s=", name);
    out[0] = '\0';
    const char *start = strstr(tag, key);
    if (!start || start >= end) return;
    start += strlen(key);
    char quote = *start++;
    if (quote != '"' && quote != '\'') return;
    const char *stop = memchr(start, quote, end - start);
    if (stop) pb_decode(start, stop - start, out, capacity);
}

static int pb_tbook(const char *text)
{
    if (!strstr(text, "<tbook")) return 0;
    for (const char *p = strstr(text, "<contact"); p; p = strstr(p, "<contact")) {
        const char *end = strstr(p, "</contact>");
        if (!end) break;
        char first[96], last[96], name[200];
        pb_element(p, end, "first_name", first, sizeof(first));
        pb_element(p, end, "last_name", last, sizeof(last));
        snprintf(name, sizeof(name), "%s%s%s", first, first[0] && last[0] ? " " : "", last);
        int index = 0;
        for (const char *n = strstr(p, "<number "); n && n < end; n = strstr(n + 1, "<number ")) {
            const char *tag_end = strchr(n, '>');
            if (!tag_end || tag_end > end) break;
            char number[64], type[16];
            pb_attribute(n, tag_end, "no", number, sizeof(number));
            pb_attribute(n, tag_end, "type", type, sizeof(type));
            if (!number[0]) continue;
            pb_add(name, number, strlen(number),
                   !index ? 0 : !strcmp(type, "mobile") ? 1 : !strcmp(type, "home") ? 2 : index + 1);
            index++;
        }
        p = end;
    }
    return 1;
}

static int pb_http(const char *url, const char *which)
{
    char host[64], path[512];
    unsigned port = 80;
    if (strncmp(url, "http://", 7)) return pb_fail(which, -1);
    const char *start = url + 7, *slash = strchr(start, '/'), *colon = strchr(start, ':');
    if (!slash) slash = start + strlen(start);
    if (colon && colon < slash) {
        port = strtoul(colon + 1, NULL, 10);
    } else colon = slash;
    if ((size_t)(colon - start) >= sizeof(host)) return pb_fail(which, -1);
    memcpy(host, start, colon - start);
    host[colon - start] = '\0';
    snprintf(path, sizeof(path), "%s", *slash ? slash : "/");
    int fd = pb_connect(host, port);
    if (fd < 0) return pb_fail(which, -1);
    char request[700];
    int size = snprintf(request, sizeof(request), "GET %s HTTP/1.0\r\nHost: %s:%u\r\n"
                        "User-Agent: snomD785/10.1.73.16\r\nConnection: close\r\n\r\n", path, host, port);
    size_t total = 0;
    int ok = 0;
    if (size <= 0 || (size_t)size >= sizeof(request) || send(fd, request, size, MSG_NOSIGNAL) != size) goto done;
    for (;;) {
        ssize_t count = read(fd, pb_data + total, PB_RESPONSE - total);
        if (count < 0) goto done;
        if (!count) break;
        total += count;
        if (total == PB_RESPONSE) goto done;
    }
    pb_data[total] = '\0';
    int code;
    char *body = strstr((char *)pb_data, "\r\n\r\n");
    if (!body || sscanf((char *)pb_data, "HTTP/1.%*d %d", &code) != 1 || code != 200) goto done;
    ok = pb_tbook(body + 4);
done:
    close(fd);
    return ok ? 1 : pb_fail(which, -1);
}

/* -------- output and reload ---------------------------------------------- */
static int pb_render(char *out, size_t capacity)
{
    size_t used = snprintf(out, capacity, "[Info]\nCount=%d\nCharset=UTF-8\n", pb_count);
    for (int i = 0; i < pb_count && used < capacity; i++)
        used += snprintf(out + used, capacity - used, "\n[Contact_%03d]\nIndex=%d\nName=%s\nNum=%s\n",
                         i + 1, i + 1, pb_book[i].name, pb_book[i].number);
    return used < capacity ? (int)used : -1;
}

static int pb_same(const char *path, const char *text, size_t length)
{
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    static char current[PB_MAX * 128 + 64];
    size_t got = fread(current, 1, sizeof(current), file);
    fclose(file);
    return got == length && !memcmp(current, text, length);
}

static int pb_store(const char *path, const char *text, size_t length)
{
    char next[160];
    snprintf(next, sizeof(next), "%s.next", path);
    FILE *file = fopen(next, "wb");
    if (!file) return 0;
    int ok = fwrite(text, 1, length, file) == length;
    if (fflush(file) || fsync(fileno(file))) ok = 0;
    if (fclose(file)) ok = 0;
    if (ok) chmod(next, 0644);
    if (!ok || rename(next, path)) { unlink(next); return 0; }
    return 1;
}

static void pb_notify(int mark)
{
    char port_text[8] = "", line[96], section[16] = "";
    FILE *ipc = fopen("/etc/sip/ipc.conf", "r");
    while (ipc && fgets(line, sizeof(line), ipc)) {
        if (line[0] == '[') snprintf(section, sizeof(section), "%.*s", (int)strcspn(line, "\r\n"), line);
        else if (!strcmp(section, "[CM]") && !strncmp(line, "Port=", 5))
            snprintf(port_text, sizeof(port_text), "%.*s", (int)strcspn(line + 5, " \t\r\n"), line + 5);
    }
    if (ipc) fclose(ipc);
    unsigned port = port_text[0] ? strtoul(port_text, NULL, 10) : 8700;
    static const char message[] =
        "CM/PROV prov2cm_noti_profile_update(int,str,str,str,int) 0 PHONEBOOK {} SUCCESS 0 ";
    struct sockaddr_in cm = {.sin_family = AF_INET, .sin_port = htons(port), .sin_addr = {htonl(INADDR_LOOPBACK)}};
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return;
    if (sendto(fd, message, sizeof(message) - 1, 0, (struct sockaddr *)&cm, sizeof(cm)) == (ssize_t)sizeof(message) - 1 && mark) {
        int marker = open(PB_NOTIFIED, O_WRONLY | O_CREAT, 0600);
        if (marker >= 0) close(marker);
    }
    close(fd);
}

/* At boot, before the network: put back the last good phonebook. */
static void pb_restore(const char *cache)
{
    static char text[PB_MAX * 128 + 64];
    char mode[16];
    /* Manual mode never shows the Yeastar directory, not even the old copy. */
    if (pb_value(SETTINGS "yeastar.conf", "Mode", mode, sizeof(mode)) && !strcmp(mode, "manual")) return;
    FILE *file = fopen(cache, "rb");
    if (!file) return;
    size_t length = fread(text, 1, sizeof(text), file);
    fclose(file);
    if (!length || length == sizeof(text) || strncmp(text, "[Info]", 6)) return;
    if (!pb_same(PB_FILE, text, length) && !pb_store(PB_FILE, text, length)) return;
    /* callmgr may not be listening yet: the first refresh notifies again. */
    pb_notify(0);
}

static int phonebook(const char *settings, const char *cache, const char *output)
{
    alarm(60);
    char personal[512], company[512];
    if (access(settings, R_OK)) { puts("failed settings"); return 1; }
    pb_italian = 0;
    FILE *cm = fopen("/configs/sip/cm.conf", "r");
    char line[128];
    while (cm && fgets(line, sizeof(line), cm))
        if (!strncmp(line, "Language", 8) && strstr(line, "ITA")) pb_italian = 1;
    if (cm) fclose(cm);
    int ok = pb_ldap(settings);
    if (ok && pb_value(settings, "Company", company, sizeof(company)) && company[0])
        ok = pb_http(company, "http-company");
    if (ok && pb_value(settings, "Personal", personal, sizeof(personal)) && personal[0])
        ok = pb_http(personal, "http-personal");
    if (!ok) { printf("failed %s\n", pb_error); return 1; }
    static char text[PB_MAX * 128 + 64];
    int length = pb_render(text, sizeof(text));
    if (length < 0) { puts("failed render"); return 1; }
    int changed = !pb_same(output, text, length);
    if (changed && !pb_store(output, text, length)) { puts("failed write"); return 1; }
    if (cache[0] && !pb_same(cache, text, length)) pb_store(cache, text, length);
    if (changed || access(PB_NOTIFIED, F_OK)) {
        pb_notify(1);
        if (pb_offered > pb_count) printf("updated %d/%d\n", pb_count, pb_offered);
        else printf("updated %d\n", pb_count);
    } else printf("unchanged %d\n", pb_count);
    return 0;
}

static void run_worker(int socket_fd, const char *action)
{
    pid_t child = fork();
    if (child < 0) return;
    if (!child) {
        if (socket_fd >= 0) {
            if (dup2(socket_fd, MANAGED_FD) < 0 || setenv("SMT_YEASTAR_MANAGED", "1", 1)) _exit(1);
            if (socket_fd != MANAGED_FD) close(socket_fd);
        }
        execl("/bin/sh", "sh", WORKER, action, (char *)NULL);
        _exit(1);
    }
    while (waitpid(child, NULL, 0) < 0 && errno == EINTR) {}
}

static void manage(void)
{
    umask(077);
    mkdir(RUNTIME, 0700);
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in local = {.sin_family = AF_INET, .sin_port = htons(CONTROL_PORT)};
    if (fd < 0 || bind(fd, (struct sockaddr *)&local, sizeof(local))) {
        if (fd >= 0) close(fd);
        fd = -1;
        fprintf(stderr, "Porta Yeastar per la gestione remota non disponibile.\n");
    }
    pb_restore(PB_CACHE);
    run_worker(fd, "boot");
    run_worker(-1, "phonebook");
    time_t phonebook_at = time(NULL);
    struct pollfd listener = {fd, POLLIN, 0};
    char packet[SIP_LIMIT];
    for (;;) {
        int worked = 1;
        if (!unlink(REBOOT)) run_worker(fd, "remote-reboot");
        else if (!unlink(REPROVISION)) run_worker(fd, "remote-reprovision");
        else if (!unlink(REFRESH)) run_worker(fd, "refresh");
        else worked = 0;
        time_t now = time(NULL);
        if (worked || now - phonebook_at >= PB_INTERVAL || now < phonebook_at) {
            run_worker(-1, "phonebook");
            phonebook_at = time(NULL);
        }
        if (poll(&listener, 1, 1000) > 0 && (listener.revents & POLLIN)) {
            struct sockaddr_in peer;
            if (receive_sip(fd, packet, &peer) > 0) control_notify(fd, packet, &peer);
        }
    }
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--manage")) {
        manage();
        return 0;
    }
    if ((argc == 4 || argc == 5) && !strcmp(argv[1], "--phonebook"))
        return phonebook(argv[2], argv[3], argc == 5 ? argv[4] : PB_FILE);
    if (argc != 2 && argc != 3) return 2;
    alarm(12);
    char host[INET_ADDRSTRLEN], path[512];
    if (!provisioning_path(argc == 3 ? argv[2] : "", host, path, sizeof(path))) return 3;
    const char *details = getenv("SMT_YEASTAR_URL_FILE");
    if (details) {
        FILE *out = fopen(details, "w");
        if (out) {
            fprintf(out, "http://%s:%d%s\n", host, PROFILE_PORT, path);
            fclose(out);
        }
    }
    if (!download(host, path, argv[1])) return 4;
    puts(host);
    return 0;
}
