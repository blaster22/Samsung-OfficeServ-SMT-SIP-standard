/* Local SIP event notifications for Samsung SMT. Call signalling remains in callmgr. */
#define _DEFAULT_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/if_ether.h>
#include <linux/filter.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CONFIG "/configs/smt-admin-web/actions.conf"
#define LOCAL_EVENTS "/var/tmp/smt-actions.sock"
#define HTTP_CLIENT "/bin/busybox"
enum { URL_LIMIT = 256, CALLS = 24, SIP_BUFFER = 8192, SETUP_TIMEOUT = 180, CLOSED_TIMEOUT = 35 };

enum phase { UNUSED, SETUP, RINGING, TALKING, CLOSED };

struct call {
    char id[120], local[40], remote[40];
    enum phase phase;
    int incoming, held, requested_hold;
    unsigned hold_sequence;
    time_t updated, connected;
};

struct notification {
    char event[24], call_id[120], local[40], remote[40];
    unsigned long duration;
};

struct sip {
    char *id, *method, *from, *to, *body, *event, *expires;
    int status, request, reinvite;
    unsigned sequence;
};

static struct call calls[CALLS];
static int queue_fd = -1, active, ringing, registered;
static const char *phone_ip, *model;

static void emit(const char *event, const struct call *call, time_t now)
{
    struct notification item = {0};
    if (access(CONFIG, R_OK)) return;
    snprintf(item.event, sizeof(item.event), "%s", event);
    if (call) {
        memcpy(item.call_id, call->id, sizeof(item.call_id));
        memcpy(item.local, call->local, sizeof(item.local));
        memcpy(item.remote, call->remote, sizeof(item.remote));
        if (call->connected && now > call->connected) item.duration = (unsigned long)(now - call->connected);
    }
    if (write(queue_fd, &item, sizeof(item)) != sizeof(item))
        fprintf(stderr, "Action URL %s: coda piena o chiusa\n", event);
}

static int configured_url(const char *event, char url[URL_LIMIT + 1])
{
    FILE *file = fopen(CONFIG, "r");
    if (!file) return 0;
    char line[URL_LIMIT + 32];
    size_t length = strlen(event);
    int found = 0;
    while (fgets(line, sizeof(line), file)) {
        line[strcspn(line, "\r\n")] = 0;
        if (strncmp(line, event, length) || line[length] != '=') continue;
        const char *value = line + length + 1;
        if (*value && strlen(value) <= URL_LIMIT) {
            strcpy(url, value);
            found = 1;
        }
        break;
    }
    fclose(file);
    return found;
}

static int identifier(int c)
{
    return isalnum((unsigned char)c) || c == '_';
}

static int expand_path(const char *input, const struct notification *item, char *out, size_t capacity)
{
    char duration[24];
    snprintf(duration, sizeof(duration), "%lu", item->duration);
    const char *const keys[] = {"event", "ip", "model", "call_id", "local_number", "remote_number", "duration"};
    const char *const values[] = {item->event, phone_ip, model, item->call_id, item->local, item->remote, duration};
    size_t used = 0;
    static const char digits[] = "0123456789ABCDEF";
    while (*input) {
        if (*input != '$') {
            if (used + 1 >= capacity || *input <= ' ' || *input >= 127 || *input == '#') return 0;
            out[used++] = *input++;
            continue;
        }
        const char *name = ++input;
        while (identifier(*input)) ++input;
        size_t length = (size_t)(input - name), index;
        for (index = 0; index < sizeof(keys) / sizeof(keys[0]); ++index)
            if (strlen(keys[index]) == length && !strncmp(name, keys[index], length)) break;
        if (index == sizeof(keys) / sizeof(keys[0])) return 0;
        for (const unsigned char *p = (const unsigned char *)values[index]; *p; ++p) {
            if (isalnum(*p) || strchr("-._~", *p)) {
                if (used + 1 >= capacity) return 0;
                out[used++] = (char)*p;
            } else {
                if (used + 3 >= capacity) return 0;
                out[used++] = '%'; out[used++] = digits[*p >> 4]; out[used++] = digits[*p & 15];
            }
        }
    }
    out[used] = 0;
    return used != 0;
}

static int dispatch(char *url, const struct notification *item)
{
    if (strncmp(url, "http://", 7)) return -1;
    char *host = url + 7, *path = strchr(host, '/');
    if (!path) return -1;
    char endpoint[24], expanded[1024], request[1060];
    size_t length = (size_t)(path - host);
    if (length >= sizeof(endpoint)) return -1;
    memcpy(endpoint, host, length); endpoint[length] = 0;
    char *port_text = strchr(endpoint, ':');
    unsigned long port = 80;
    if (port_text) {
        *port_text++ = 0;
        char *end;
        if (!isdigit((unsigned char)*port_text)) return -1;
        port = strtoul(port_text, &end, 10);
        if (*end || !port || port > 65535) return -1;
    }
    struct in_addr peer;
    if (inet_pton(AF_INET, endpoint, &peer) != 1 || !peer.s_addr ||
        (ntohl(peer.s_addr) >> 28) >= 14 || !expand_path(path, item, expanded, sizeof(expanded))) return -1;
    int size = snprintf(request, sizeof(request), "http://%s:%lu%s", endpoint, port, expanded);
    if (size <= 0 || (size_t)size >= sizeof(request)) return -1;
    pid_t fetch = fork();
    if (fetch < 0) return -1;
    if (!fetch) {
        /* argv keeps characters such as '&' out of shell syntax. */
        execl(HTTP_CLIENT, "busybox", "wget", "-q", "-O", "/dev/null", request, (char *)NULL);
        _exit(127);
    }
    int status;
    for (unsigned attempt = 0; attempt < 120; ++attempt) {
        pid_t finished = waitpid(fetch, &status, WNOHANG);
        if (finished == fetch) return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 200 : -1;
        if (finished < 0 && errno != EINTR) return -1;
        usleep(25000);
    }
    kill(fetch, SIGKILL);
    while (waitpid(fetch, &status, 0) < 0 && errno == EINTR) {}
    return -1;
}

static void deliver(int fd)
{
    struct notification item;
    for (;;) {
        ssize_t size = read(fd, &item, sizeof(item));
        if (size < 0 && errno == EINTR) continue;
        if (size != sizeof(item)) break;
        char url[URL_LIMIT + 1];
        if (configured_url(item.event, url)) {
            int status = dispatch(url, &item);
            if (status < 200 || status >= 300)
                fprintf(stderr, "Action URL %s: esito %d\n", item.event, status);
        }
    }
}

static char *header_value(char *line, const char *name)
{
    size_t length = strlen(name);
    if (strncasecmp(line, name, length) || line[length] != ':') return NULL;
    char *value = line + length + 1;
    while (*value == ' ' || *value == '\t') ++value;
    return value;
}

static int parse(char *data, struct sip *message)
{
    char *body = strstr(data, "\r\n\r\n");
    if (!body) return 0;
    *body = 0;
    message->body = body + 4;
    char *save, *line = strtok_r(data, "\r\n", &save);
    if (!line) return 0;
    if (!strncmp(line, "SIP/2.0 ", 8)) {
        message->status = atoi(line + 8);
        if (message->status < 100 || message->status > 699) return 0;
    } else {
        if (!strstr(line, " SIP/2.0")) return 0;
        message->request = 1;
    }
    while ((line = strtok_r(NULL, "\r\n", &save))) {
        char *value;
        if ((value = header_value(line, "Call-ID")) || (value = header_value(line, "i"))) message->id = value;
        else if ((value = header_value(line, "From")) || (value = header_value(line, "f"))) message->from = value;
        else if ((value = header_value(line, "To")) || (value = header_value(line, "t"))) message->to = value;
        else if ((value = header_value(line, "Event"))) message->event = value;
        else if ((value = header_value(line, "Expires"))) message->expires = value;
        else if ((value = header_value(line, "CSeq"))) {
            char *end;
            message->sequence = (unsigned)strtoul(value, &end, 10);
            if (value != end && (*end == ' ' || *end == '\t')) {
                while (*end == ' ' || *end == '\t') ++end;
                message->method = end;
            }
        }
    }
    message->reinvite = message->request && message->to && strstr(message->to, ";tag=") != NULL;
    return message->id && *message->id && strlen(message->id) < sizeof(calls[0].id) && message->method;
}

static void sip_user(char target[40], const char *value)
{
    if (!value) return;
    const char *uri = strstr(value, "sip:");
    if (!uri) return;
    uri += 4;
    size_t length = strcspn(uri, "@;> \t");
    if (length && length < 40 && uri[length] == '@') memcpy(target, uri, length);
}

static struct call *find_call(const char *id, int create, time_t now)
{
    struct call *free_slot = NULL;
    for (unsigned i = 0; i < CALLS; ++i) {
        struct call *call = &calls[i];
        if (call->phase != UNUSED && !strcmp(call->id, id)) return call;
        if (!free_slot && (call->phase == UNUSED || (call->phase == CLOSED && now - call->updated >= CLOSED_TIMEOUT)))
            free_slot = call;
    }
    if (create && free_slot) {
        memset(free_slot, 0, sizeof(*free_slot));
        strcpy(free_slot->id, id);
        return free_slot;
    }
    return NULL;
}

static void stop_ring(struct call *call, time_t now)
{
    if (call->phase == RINGING && --ringing == 0) emit("ring_stop", call, now);
}

static void close_call(struct call *call, time_t now, int missed)
{
    stop_ring(call, now);
    if (missed && call->phase == RINGING) emit("missed", call, now);
    call->phase = CLOSED;
    call->updated = now;
    emit("terminated", call, now);
    if (--active == 0) emit("busy_idle", call, now);
}

static void sip_event(char *data, int sent, time_t now)
{
    struct sip msg = {0};
    if (!parse(data, &msg)) return;
    const char *method = msg.method;
    if (!strcmp(method, "REGISTER") && !sent && !msg.request) {
        if (msg.status >= 200 && msg.status < 300) {
            int next = !msg.expires || strcmp(msg.expires, "0");
            if (registered != next) emit(next ? "registered" : "unregistered", NULL, now);
            registered = next;
        } else if (msg.status >= 300 && msg.status != 401 && msg.status != 407 && registered != -1) {
            registered = -1;
            emit("registration_failed", NULL, now);
        }
        return;
    }
    if (msg.request && !sent && !strcmp(method, "NOTIFY") && msg.event && !strncmp(msg.event, "message-summary", 15)) {
        emit("mwi", NULL, now);
        return;
    }
    int invite = !strcmp(method, "INVITE");
    struct call *call = find_call(msg.id, invite && msg.request && !msg.reinvite, now);
    if (!call || call->phase == CLOSED) return;
    if (call->phase == UNUSED) {
        call->phase = SETUP;
        call->incoming = !sent;
        sip_user(call->local, sent ? msg.from : msg.to);
        sip_user(call->remote, sent ? msg.to : msg.from);
        emit(sent ? "outgoing" : "incoming", call, now);
        if (++active == 1) emit("idle_busy", call, now);
    }
    call->updated = now;
    if (msg.request && (!strcmp(method, "BYE") || !strcmp(method, "CANCEL"))) {
        if (!strcmp(method, "BYE") || call->phase != TALKING) close_call(call, now, !sent);
    } else if (!strcmp(method, "REFER") && !msg.request && !sent && msg.status >= 200 && msg.status < 300) {
        emit("transfer", call, now);
    } else if (invite && call->phase == TALKING) {
        if (msg.request && sent && msg.reinvite && *msg.body) {
            call->hold_sequence = msg.sequence;
            call->requested_hold = strstr(msg.body, "a=sendonly") != NULL || strstr(msg.body, "a=inactive") != NULL;
        } else if (!msg.request && !sent && msg.sequence == call->hold_sequence && msg.status >= 200 && msg.status < 300) {
            if (call->held != call->requested_hold) emit(call->requested_hold ? "hold" : "resume", call, now);
            call->held = call->requested_hold;
            call->hold_sequence = 0;
        }
    } else if (invite && !msg.request && sent == call->incoming) {
        if (msg.status == 180 && call->incoming && call->phase == SETUP) {
            call->phase = RINGING;
            if (++ringing == 1) emit("ring_start", call, now);
        } else if (msg.status >= 200 && msg.status < 300) {
            stop_ring(call, now);
            call->phase = TALKING;
            call->connected = now;
            emit("established", call, now);
        } else if (msg.status >= 300 && msg.status != 401 && msg.status != 407) {
            if (msg.status == 486 || msg.status == 600) emit("busy", call, now);
            close_call(call, now, 0);
        }
    }
}

static unsigned word(const unsigned char *data)
{
    return (unsigned)data[0] * 256 + data[1];
}

static int sip_socket(unsigned port)
{
    /* On the original MIPS kernel outgoing SIP is exposed through ETH_P_ALL. */
    int fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (fd < 0) return -1;
    struct sock_filter rules[] = {
        BPF_STMT(BPF_LD | BPF_H | BPF_ABS, 12),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, ETH_P_IP, 2, 0),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, ETH_P_8021Q, 8, 0),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, 0x88a8, 7, 14),
        BPF_STMT(BPF_LD | BPF_B | BPF_ABS, 23),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, IPPROTO_UDP, 0, 12),
        BPF_STMT(BPF_LDX | BPF_B | BPF_MSH, 14),
        BPF_STMT(BPF_LD | BPF_H | BPF_IND, 14),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, port, 10, 0),
        BPF_STMT(BPF_LD | BPF_H | BPF_IND, 16),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, port, 8, 7),
        BPF_STMT(BPF_LD | BPF_B | BPF_ABS, 27),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, IPPROTO_UDP, 0, 5),
        BPF_STMT(BPF_LDX | BPF_B | BPF_MSH, 18),
        BPF_STMT(BPF_LD | BPF_H | BPF_IND, 18),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, port, 3, 0),
        BPF_STMT(BPF_LD | BPF_H | BPF_IND, 20),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, port, 1, 0),
        BPF_STMT(BPF_RET | BPF_K, 0),
        BPF_STMT(BPF_RET | BPF_K, SIP_BUFFER),
    };
    struct sock_fprog filter = {sizeof(rules) / sizeof(rules[0]), rules};
    if (setsockopt(fd, SOL_SOCKET, SO_ATTACH_FILTER, &filter, sizeof(filter)))
        perror("Action URL: filtro SIP");
    return fd;
}

static void packet(unsigned char *data, size_t size, const struct in_addr *ip, unsigned sip_port, time_t now)
{
    if (size < 14) return;
    unsigned protocol = word(data + 12);
    size_t link = 14;
    if (protocol == ETH_P_8021Q || protocol == 0x88a8) {
        if (size < 18) return;
        protocol = word(data + 16);
        link = 18;
    }
    if (protocol != ETH_P_IP) return;
    data += link;
    size -= link;
    if (size < 28 || data[0] >> 4 != 4 || data[9] != 17 || (word(data + 6) & 0x3fff)) return;
    size_t header = (data[0] & 15) * 4;
    if (header < 20 || header + 8 > size) return;
    unsigned char *udp = data + header;
    size_t length = word(udp + 4);
    if (length < 8 || header + length > size) return;
    int sent = !memcmp(data + 12, ip, 4) && word(udp) == sip_port;
    if (!sent && (memcmp(data + 16, ip, 4) || word(udp + 2) != sip_port)) return;
    udp[length] = 0;
    sip_event((char *)udp + 8, sent, now);
}

static int local_socket(void)
{
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_un here = {0};
    here.sun_family = AF_UNIX;
    strcpy(here.sun_path, LOCAL_EVENTS);
    unlink(LOCAL_EVENTS);
    if (bind(fd, (struct sockaddr *)&here, sizeof(here))) { close(fd); return -1; }
    return fd;
}

int main(int argc, char **argv)
{
    struct in_addr ip;
    if (argc != 4 || inet_pton(AF_INET, argv[1], &ip) != 1 || !ip.s_addr) return 2;
    unsigned sip_port = (unsigned)atoi(argv[3]);
    if (!sip_port || sip_port > 65535) return 2;
    phone_ip = argv[1]; model = argv[2];
    signal(SIGPIPE, SIG_IGN);
    umask(077);
    int local = local_socket(), output[2];
    if (local < 0 || pipe(output) || fcntl(output[1], F_SETFL, O_NONBLOCK) < 0) {
        perror("smt-actions"); return 1;
    }
    pid_t worker = fork();
    if (worker < 0) return 1;
    if (!worker) {
        close(output[1]); close(local);
        deliver(output[0]); return 0;
    }
    close(output[0]);
    queue_fd = output[1];
    emit("startup", NULL, time(NULL));
    struct pollfd sources[] = {{-1, POLLIN, 0}, {local, POLLIN, 0}};
    unsigned char data[SIP_BUFFER + 1];
    time_t retry_capture = 0;
    for (;;) {
        time_t now = time(NULL);
        struct stat settings;
        int configured = !stat(CONFIG, &settings) && settings.st_size > 0;
        if (configured && sources[0].fd < 0 && now >= retry_capture) {
            sources[0].fd = sip_socket(sip_port);
            if (sources[0].fd < 0) retry_capture = now + 30;
        } else if (!configured && sources[0].fd >= 0) {
            close(sources[0].fd);
            sources[0].fd = -1;
            memset(calls, 0, sizeof(calls));
            active = ringing = 0;
        }
        if (poll(sources, 2, 1000) < 0 && errno != EINTR) break;
        now = time(NULL);
        if (sources[0].revents & POLLIN) {
            ssize_t size = recv(sources[0].fd, data, SIP_BUFFER, 0);
            if (size > 0) packet(data, (size_t)size, &ip, sip_port, now);
        }
        if (sources[1].revents & POLLIN) {
            char event[24] = {0};
            if (recv(local, event, sizeof(event) - 1, 0) > 0 &&
                (!strcmp(event, "dnd_on") || !strcmp(event, "dnd_off") ||
                 !strcmp(event, "forward_on") || !strcmp(event, "forward_off"))) emit(event, NULL, now);
        }
        for (unsigned i = 0; i < CALLS; ++i)
            if ((calls[i].phase == SETUP || calls[i].phase == RINGING) && now - calls[i].updated >= SETUP_TIMEOUT)
                close_call(&calls[i], now, 1);
    }
    return 1;
}
