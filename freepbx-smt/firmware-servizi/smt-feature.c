#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

extern unsigned char *MD5(const unsigned char *, size_t, unsigned char *);

#define SIP_BUFFER 4096

#ifdef FEATURE_TRACE
#define TRACE(...) fprintf(stderr, __VA_ARGS__)
#else
#define TRACE(...) ((void)0)
#endif

struct dialog {
    int socket, port;
    char host[INET_ADDRSTRLEN], local[INET_ADDRSTRLEN];
    char user[64], line[32], password[128];
    char from[160], to[160], id[64], uri[96];
};

static int format(char *buffer, size_t size, const char *template, ...)
{
    va_list args;
    va_start(args, template);
    int length = vsnprintf(buffer, size, template, args);
    va_end(args);
    return length >= 0 && (size_t)length < size;
}

static char *trim(char *text)
{
    while (isspace((unsigned char)*text)) ++text;
    size_t size = strlen(text);
    while (size && isspace((unsigned char)text[size - 1])) text[--size] = 0;
    if (size >= 2 && text[0] == '"' && text[size - 1] == '"') {
        text[size - 1] = 0;
        ++text;
    }
    return text;
}

static int ini(const char *path, const char *wanted_section, const char *key, char *out, size_t size)
{
    FILE *file = fopen(path, "r");
    if (!file) return 0;
    char buffer[768];
    int matched = !wanted_section, found = 0;
    while (fgets(buffer, sizeof(buffer), file)) {
        char *line = trim(buffer);
        if (*line == '[' && wanted_section) {
            char *end = strchr(line, ']');
            if (end) *end = 0;
            matched = end && !strcmp(line + 1, wanted_section);
        } else if (matched) {
            char *equals = strchr(line, '=');
            if (!equals) continue;
            *equals = 0;
            if (strcmp(trim(line), key)) continue;
            found = format(out, size, "%s", trim(equals + 1));
            break;
        }
    }
    fclose(file);
    return found;
}

static int allowed(const char *value, const char *alphabet)
{
    return *value && strspn(value, alphabet) == strlen(value);
}

static int load_account(struct dialog *d)
{
    const char *status = "/var/tmp/cminfo", *cm = "/configs/sip/cm.conf";
    const char *line = "/configs/sip/line_0.conf", *section = "RegistrarServer";
    char value[24];
    struct in_addr address;
    if (!ini(status, "LINE_0", "REGSTATUS", value, sizeof(value)) || strcmp(value, "REG") ||
        !ini(status, "LINE_0", "CURREGSVRADDR", d->host, sizeof(d->host)) ||
        inet_pton(AF_INET, d->host, &address) != 1 ||
        !ini(line, "LineInfo", "LineNumber", d->line, sizeof(d->line)) ||
        !allowed(d->line, "0123456789") ||
        !ini(line, "LineInfo", "Username", d->user, sizeof(d->user)) ||
        !allowed(d->user, "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_.") ||
        !ini(line, "LineInfo", "Password", d->password, sizeof(d->password)) || !*d->password)
        return 0;
    if (ini(cm, section, "Index0_SignalType", value, sizeof(value)) &&
        strcmp(value, "0") && strcasecmp(value, "UDP")) return 0;
    d->port = 5060;
    if (ini(cm, section, "Index0_Port", value, sizeof(value)) && *value) {
        if (!allowed(value, "0123456789")) return 0;
        long port = strtol(value, NULL, 10);
        if (port < 1 || port > 65535) return 0;
        d->port = (int)port;
    }
    return 1;
}

static void hex(char *out, const unsigned char *data, size_t size)
{
    const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < size; ++i) {
        out[2 * i] = digits[data[i] >> 4];
        out[2 * i + 1] = digits[data[i] & 15];
    }
    out[2 * size] = 0;
}

static int token(char out[17])
{
    unsigned char bytes[8];
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return 0;
    ssize_t size = read(fd, bytes, sizeof(bytes));
    close(fd);
    if (size != (ssize_t)sizeof(bytes)) return 0;
    hex(out, bytes, sizeof(bytes));
    return 1;
}

static void digest(char out[33], const char *value)
{
    unsigned char bytes[16];
    MD5((const unsigned char *)value, strlen(value), bytes);
    hex(out, bytes, sizeof(bytes));
}

static int header(const char *packet, const char *key, char *value, size_t size)
{
    size_t key_length = strlen(key);
    const char *line = strstr(packet, "\r\n");
    while (line && *(line += 2) != '\r') {
        const char *end = strstr(line, "\r\n");
        if (!end) break;
        if ((size_t)(end - line) > key_length && !strncasecmp(line, key, key_length) && line[key_length] == ':') {
            line += key_length + 1;
            while (line < end && (*line == ' ' || *line == '\t')) ++line;
            return format(value, size, "%.*s", (int)(end - line), line);
        }
        line = end;
    }
    return 0;
}

static int parameter(const char *challenge, const char *key, char *value, size_t size)
{
    size_t length = strlen(key);
    challenge = strchr(challenge, ' ');
    while (challenge) {
        while (*challenge == ' ' || *challenge == ',') ++challenge;
        const char *equals = strchr(challenge, '=');
        if (!equals) return 0;
        const char *start = equals + 1;
        int quoted = *start == '"';
        if (quoted) ++start;
        const char *end = quoted ? strchr(start, '"') : start + strcspn(start, ", ");
        if (!end) return 0;
        if ((size_t)(equals - challenge) == length && !strncasecmp(challenge, key, length))
            return format(value, size, "%.*s", (int)(end - start), start);
        challenge = *end ? end + quoted : NULL;
    }
    return 0;
}

static int auth(struct dialog *d, const char *packet, char *out, size_t size)
{
    char challenge[768], realm[128], nonce[192], opaque[128], algorithm[32], qop[64];
    char cnonce[17], a1[33], a2[33], response[33], text[640], options[240] = "";
    if (!header(packet, "WWW-Authenticate", challenge, sizeof(challenge)) ||
        strncasecmp(challenge, "Digest ", 7) || !parameter(challenge, "realm", realm, sizeof(realm)) ||
        !parameter(challenge, "nonce", nonce, sizeof(nonce)) ||
        (parameter(challenge, "algorithm", algorithm, sizeof(algorithm)) && strcasecmp(algorithm, "MD5")) ||
        !format(text, sizeof(text), "%s:%s:%s", d->user, realm, d->password)) return 0;
    digest(a1, text);
    if (!format(text, sizeof(text), "INVITE:%s", d->uri)) return 0;
    digest(a2, text);
    if (parameter(challenge, "qop", qop, sizeof(qop))) {
        char *item = strtok(qop, ",");
        while (item && strcmp(trim(item), "auth")) item = strtok(NULL, ",");
        if (!item || !token(cnonce) ||
            !format(options, sizeof(options), ", qop=auth, nc=00000001, cnonce=\"%s\"", cnonce) ||
            !format(text, sizeof(text), "%s:%s:00000001:%s:auth:%s", a1, nonce, cnonce, a2)) return 0;
    } else if (!format(text, sizeof(text), "%s:%s:%s", a1, nonce, a2)) return 0;
    digest(response, text);
    if (parameter(challenge, "opaque", opaque, sizeof(opaque))) {
        size_t used = strlen(options);
        if (!format(options + used, sizeof(options) - used, ", opaque=\"%s\"", opaque)) return 0;
    }
    return format(out, size, "Authorization: Digest username=\"%s\", realm=\"%s\", nonce=\"%s\", "
                  "uri=\"%s\", algorithm=MD5, response=\"%s\"%s\r\n",
                  d->user, realm, nonce, d->uri, response, options);
}

static int request(struct dialog *d, const char *type, const char *uri, const char *to, int sequence,
                   const char *branch, const char *body, const char *authorization)
{
    char packet[SIP_BUFFER];
    if (!format(packet, sizeof(packet), "%s %s SIP/2.0\r\nVia: SIP/2.0/UDP %s:%d;branch=z9hG4bK%s;rport\r\n"
                  "Max-Forwards: 70\r\nFrom: %s\r\nTo: %s\r\nCall-ID: %s\r\nCSeq: %d %s\r\n"
                  "Contact: <sip:%s@%s:%d>\r\n%s%sContent-Length: %u\r\n\r\n%s",
                  type, uri, d->local, d->port, branch, d->from, to, d->id, sequence, type,
                  d->line, d->local, d->port, authorization,
                  *body ? "Content-Type: application/sdp\r\n" : "", (unsigned)strlen(body), body)) return 0;
    ssize_t sent = send(d->socket, packet, strlen(packet), 0);
    TRACE("%s %d: %ld byte, errno %d\n", type, sequence, (long)sent, sent < 0 ? errno : 0);
    if (sequence == 1 && !strcmp(type, "INVITE")) TRACE("%s", packet);
    return sent == (ssize_t)strlen(packet);
}

static int receive(struct dialog *d, char packet[SIP_BUFFER], int milliseconds)
{
    struct pollfd read_fd = {d->socket, POLLIN, 0};
    if (poll(&read_fd, 1, milliseconds) != 1 || !(read_fd.revents & POLLIN)) {
        TRACE("poll: eventi %d\n", read_fd.revents);
        return 0;
    }
    ssize_t received = recv(d->socket, packet, SIP_BUFFER - 1, 0);
    if (received < 1) return 0;
    packet[received] = 0;
    TRACE("SIP: %.*s\n", (int)strcspn(packet, "\r\n"), packet);
    char id[64];
    return header(packet, "Call-ID", id, sizeof(id)) && !strcmp(id, d->id);
}

static int invite(struct dialog *d, int sequence, const char *branch, const char *authorization,
                  const char *body, char packet[SIP_BUFFER])
{
    if (!request(d, "INVITE", d->uri, d->to, sequence, branch, body, authorization)) return 0;
    for (int attempt = 0; attempt < 4; ++attempt) {
        if (!receive(d, packet, 600)) {
            if (!attempt) request(d, "INVITE", d->uri, d->to, sequence, branch, body, authorization);
            continue;
        }
        int status = 0, cseq = 0;
        char value[64];
        if (sscanf(packet, "SIP/2.0 %d", &status) == 1 && status >= 200 &&
            header(packet, "CSeq", value, sizeof(value)) && sscanf(value, "%d", &cseq) == 1 && cseq == sequence)
            return status;
    }
    return 0;
}

static int finish(struct dialog *d, const char *to, const char *answer)
{
    char contact[192], branch[17], packet[SIP_BUFFER];
    if (!header(answer, "Contact", contact, sizeof(contact)) || !token(branch)) return 0;
    char *uri = strchr(contact, '<');
    char *end = uri ? strchr(++uri, '>') : NULL;
    if (!end || strncmp(uri, "sip:", 4)) return 0;
    *end = 0;
    const char *sdp = strstr(answer, "\r\n\r\n");
    if (!request(d, "ACK", uri, to, 2, branch, "", "")) return 0;
    if (sdp && strstr(sdp, "\r\na=inactive\r\n")) {
        /* L'annuncio dell'inoltro può includere la lettura del destinatario. */
        int waits = !strncmp(d->uri, "sip:*72", 7) ? 24 : 10;
        for (int i = 0; i < waits; ++i) {
            if (!receive(d, packet, 500)) continue;
            if (!strncmp(packet, "SIP/2.0 200 ", 12)) {
                request(d, "ACK", uri, to, 2, branch, "", "");
                continue;
            }
            char via[256], from[192], destination[192], sequence[64];
            if (strncmp(packet, "BYE ", 4) || !header(packet, "Via", via, sizeof(via)) ||
                !header(packet, "From", from, sizeof(from)) || !header(packet, "To", destination, sizeof(destination)) ||
                !header(packet, "CSeq", sequence, sizeof(sequence)) || strcmp(destination, d->from) || strcmp(from, to))
                continue;
            if (format(packet, sizeof(packet), "SIP/2.0 200 OK\r\nVia: %s\r\nFrom: %s\r\nTo: %s\r\n"
                       "Call-ID: %s\r\nCSeq: %s\r\nContent-Length: 0\r\n\r\n",
                       via, from, destination, d->id, sequence)) {
                send(d->socket, packet, strlen(packet), 0);
                return 1;
            }
        }
    }
    if (token(branch)) request(d, "BYE", uri, to, 3, branch, "", "");
    return 0;
}

static int socket_address(int operation, int fd, struct sockaddr_in *address)
{
#if defined(__mips__) && defined(__MIPSEL__)
    register long v0 __asm__("$2") = operation;
    register long a0 __asm__("$4") = fd;
    register long a1 __asm__("$5") = (long)address;
    register long a2 __asm__("$6") = sizeof(*address);
    register long error __asm__("$7");
    __asm__ volatile ("syscall" : "+r"(v0), "=r"(error)
                      : "r"(a0), "r"(a1), "r"(a2) : "memory", "$3", "$8", "$9",
                        "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25");
    return error ? -(int)v0 : (int)v0;
#else
    if (operation == 4169) return bind(fd, (struct sockaddr *)address, sizeof(*address));
    return connect(fd, (struct sockaddr *)address, sizeof(*address));
#endif
}

static int transaction(struct dialog *d, const char *code)
{
    char unique[17], tag[17], branch[17], body[320], packet[SIP_BUFFER], to[192], authorization[640];
    struct sockaddr_in remote = {0}, local = {0};
    remote.sin_family = AF_INET;
    int authority_port = d->port;
    local.sin_family = AF_INET;
    if (!token(unique)) return 0;
    unsigned char *local_port = (unsigned char *)&local.sin_port;
    int bound = 0;
    for (int attempt = 0; attempt < 8 && !bound; ++attempt) {
        int port = 27000 + (getpid() + unique[0] * 19 + unique[1] + attempt) % 4000;
        local_port[0] = (unsigned char)(port >> 8);
        local_port[1] = (unsigned char)port;
        TRACE("bind raw: %02x %02x %02x %02x, sizeof=%u\n",
              ((unsigned char *)&local)[0], ((unsigned char *)&local)[1],
              ((unsigned char *)&local)[2], ((unsigned char *)&local)[3], (unsigned)sizeof(local));
        bound = !socket_address(4169, d->socket, &local);
        if (bound) d->port = port;
    }
    if (!bound || inet_pton(AF_INET, d->host, &remote.sin_addr) != 1) return 0;
    volatile unsigned char *remote_port = (volatile unsigned char *)&remote.sin_port;
    unsigned int wire_port = (unsigned int)authority_port;
    remote_port[0] = (unsigned char)(wire_port / 256u);
    remote_port[1] = (unsigned char)(wire_port % 256u);
    TRACE("connect raw: %02x %02x %02x %02x, sizeof=%u\n",
          ((unsigned char *)&remote)[0], ((unsigned char *)&remote)[1],
          ((unsigned char *)&remote)[2], ((unsigned char *)&remote)[3], (unsigned)sizeof(remote));
    if (socket_address(4170, d->socket, &remote)) return 0;
    socklen_t local_size = sizeof(local);
    if (getsockname(d->socket, (struct sockaddr *)&local, &local_size) ||
        !inet_ntop(AF_INET, &local.sin_addr, d->local, sizeof(d->local)) ||
        !token(tag) || !token(branch)) return 0;
#ifdef FEATURE_TRACE
    struct sockaddr_in peer = {0};
    socklen_t peer_size = sizeof(peer);
    char peer_ip[INET_ADDRSTRLEN];
    int socket_type = 0;
    socklen_t type_size = sizeof(socket_type);
    if (!getpeername(d->socket, (struct sockaddr *)&peer, &peer_size) &&
        inet_ntop(AF_INET, &peer.sin_addr, peer_ip, sizeof(peer_ip)) &&
        !getsockopt(d->socket, SOL_SOCKET, SO_TYPE, &socket_type, &type_size)) {
        const unsigned char *peer_port = (const unsigned char *)&peer.sin_port;
        TRACE("peer %s:%u, socket %d, locale %s:%u\n", peer_ip,
              (unsigned)peer_port[0] * 256 + peer_port[1], socket_type, d->local,
              (unsigned)local_port[0] * 256 + local_port[1]);
    }
#endif
    if (!format(d->uri, sizeof(d->uri), "sip:%s@%s:%d", code, d->host, authority_port) ||
        !format(d->from, sizeof(d->from), "<sip:%s@%s>;tag=%s", d->line, d->host, tag) ||
        !format(d->to, sizeof(d->to), "<%s>", d->uri) ||
        !format(d->id, sizeof(d->id), "%s@%s", unique, d->local) ||
        !format(body, sizeof(body), "v=0\r\no=- 1 1 IN IP4 %s\r\ns=Samsung DND\r\nc=IN IP4 %s\r\n"
                "t=0 0\r\nm=audio 40544 RTP/AVP 0 8\r\na=rtpmap:0 PCMU/8000\r\n"
                "a=rtpmap:8 PCMA/8000\r\na=inactive\r\n", d->local, d->local)) return 0;
    int status = invite(d, 1, branch, "", body, packet);
    if (!status || !header(packet, "To", to, sizeof(to))) return 0;
    request(d, "ACK", d->uri, to, 1, branch, "", "");
    if (status != 401 || !auth(d, packet, authorization, sizeof(authorization)) || !token(branch)) return 0;
    status = invite(d, 2, branch, authorization, body, packet);
    if (!status || !header(packet, "To", to, sizeof(to))) return 0;
    if (status == 200) return finish(d, to, packet);
    request(d, "ACK", d->uri, to, 2, branch, "", "");
    return 0;
}

static void notify_action(const char *code)
{
    const char *event = !strcmp(code, "*78") ? "dnd_on" : !strcmp(code, "*79") ? "dnd_off" :
                        !strcmp(code, "*73") ? "forward_off" : "forward_on";
    struct sockaddr_un destination = {0};
    destination.sun_family = AF_UNIX;
    strcpy(destination.sun_path, "/var/tmp/smt-actions.sock");
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (fd < 0) return;
    sendto(fd, event, strlen(event), MSG_DONTWAIT, (struct sockaddr *)&destination, sizeof(destination));
    close(fd);
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    const char *code = argv[1];
    if (strcmp(code, "*78") && strcmp(code, "*79") && strcmp(code, "*73") &&
        (strncmp(code, "*72", 3) || strlen(code) > 24 || !allowed(code + 3, "0123456789"))) return 2;
    char activate[16], deactivate[16], preferred[INET_ADDRSTRLEN] = "",
         managed[INET_ADDRSTRLEN] = "", translated[28];
    int freepbx = ini("/configs/sip/service.conf", "DND", "Act", activate, sizeof(activate)) &&
                  !strcmp(activate, "*78") &&
                  ini("/configs/sip/service.conf", "DND", "Deact", deactivate, sizeof(deactivate)) &&
                  !strcmp(deactivate, "*79");
    ini("/configs/smt-admin-web/yeastar.conf", NULL, "Server", preferred, sizeof(preferred));
    ini("/configs/smt-admin-web/yeastar-peer", NULL, "Server", managed, sizeof(managed));
    if (!freepbx && !*preferred && !*managed) return 6;
    struct dialog dialog = {0};
    if (!load_account(&dialog)) return 3;
    int yeastar = !strcmp(preferred, dialog.host) || !strcmp(managed, dialog.host);
    if (yeastar) {
        if (!strcmp(code, "*78")) code = "*93";
        else if (!strcmp(code, "*79")) code = "*91";
        else if (!strcmp(code, "*73")) code = "*031";
        else {
            if (!format(translated, sizeof(translated), "*31%s", code + 3)) return 2;
            code = translated;
        }
    } else if (!freepbx) return 6;
    dialog.socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (dialog.socket < 0) return 4;
    int acknowledged = transaction(&dialog, code);
    close(dialog.socket);
    if (acknowledged) notify_action(argv[1]);
    return acknowledged ? 0 : 5;
}
