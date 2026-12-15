/* Samsung SMT local console and LCD bridge. */
#define _DEFAULT_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

/* Interfaces exported by the OpenSSL already installed on the handset. */
typedef struct evp_md_st EVP_MD;
extern const EVP_MD *EVP_sha256(void);
extern unsigned char *HMAC(const EVP_MD *, const void *, int, const unsigned char *,
                           size_t, unsigned char *, unsigned int *);

enum { AUTH_BYTES = 112, NONCE_BYTES = 16, TAG_BYTES = 32, FRAME_MAX = 2048,
       MODEL_TAG_BYTES = 4, KEY_COUNT = 24, LABEL_BYTES = 64 };
static const char frame_name[] = "smt-remote.bmp";
static const char jog_state[] = "/var/tmp/smt-ui-jog";
static const char auth_path[] = "/configs/smt-admin-web/auth";

static struct sockaddr_in address(const char *ip, unsigned port)
{
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    unsigned char *bytes = (unsigned char *)&addr.sin_port;
    bytes[0] = (unsigned char)(port / 256);
    bytes[1] = (unsigned char)(port % 256);
    inet_pton(AF_INET, ip, &addr.sin_addr);
    return addr;
}

static int send_all(int fd, const unsigned char *data, size_t remaining)
{
    while (remaining) {
        ssize_t size = send(fd, data, remaining, 0);
        if (size <= 0) return 0;
        data += size;
        remaining -= (size_t)size;
    }
    return 1;
}

static int read_all(int fd, unsigned char *data, size_t remaining)
{
    while (remaining) {
        ssize_t size = read(fd, data, remaining);
        if (size <= 0) return 0;
        data += size;
        remaining -= (size_t)size;
    }
    return 1;
}

static void deadline(int fd, int seconds)
{
    struct timeval interval = {seconds, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &interval, sizeof(interval));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &interval, sizeof(interval));
}

static int listener(const char *ip, unsigned port, int type)
{
    int fd = socket(AF_INET, type, 0);
    if (fd < 0) return -1;
    if (type == SOCK_STREAM) {
        int set = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &set, sizeof(set));
    }
    struct sockaddr_in local = address(ip, port);
    if (bind(fd, (struct sockaddr *)&local, sizeof(local)) ||
        (type == SOCK_STREAM && listen(fd, 1))) {
        close(fd);
        return -1;
    }
    return fd;
}

static int prompt(int fd)
{
    const char saved[] = "MXP>";
    unsigned found = 0;
    unsigned char data[256];
    for (unsigned attempt = 0; attempt < 32; ++attempt) {
        ssize_t size = recv(fd, data, sizeof(data), 0);
        if (size <= 0) return 0;
        for (ssize_t index = 0; index < size; ++index) {
            if (data[index] == saved[found]) ++found;
            else found = data[index] == saved[0];
            if (found == sizeof(saved) - 1) return 1;
        }
    }
    return 0;
}

static int console_open(void)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    deadline(fd, 2);
    struct sockaddr_in remote = address("127.0.0.1", 8088);
    if (connect(fd, (struct sockaddr *)&remote, sizeof(remote))) {
        perror("connessione a MXP");
        close(fd);
        return -1;
    }
    if (!prompt(fd)) {
        fputs("Prompt MXP assente\n", stderr);
        close(fd);
        return -1;
    }
    return fd;
}

static unsigned be16(const volatile unsigned char *data)
{
    return (unsigned)data[0] * 256 + data[1];
}

static unsigned capture(int console, int tftp, unsigned char *frame, int desi)
{
    static const char primary[] = "scrdump 127.0.0.1 smt-remote.bmp\r\n";
    static const char secondary[] = "scrdump_desi 127.0.0.1 smt-remote.bmp\r\n";
    const char *request = desi ? secondary : primary;
    if (!send_all(console, (const unsigned char *)request, strlen(request))) return 0;
    unsigned char packet[516];
    struct sockaddr_in peer;
    socklen_t address_size = sizeof(peer);
    ssize_t size = recvfrom(tftp, packet, sizeof(packet), 0, (struct sockaddr *)&peer, &address_size);
    if (size < (ssize_t)(2 + sizeof(frame_name)) || be16(packet) != 2 ||
        memcmp(packet + 2, frame_name, sizeof(frame_name))) {
        if (size < 0) perror("ricezione scrdump");
        else fprintf(stderr, "Richiesta TFTP inattesa (%ld byte, codice %u, nome %.*s)\n",
                     (long)size, size >= 2 ? be16(packet) : 0,
                     size > 2 ? (int)size - 2 : 0, (char *)packet + 2);
        return 0;
    }

    int transfer = socket(AF_INET, SOCK_DGRAM, 0);
    if (transfer < 0) return 0;
    deadline(transfer, 1);
    struct sockaddr_in local = address("127.0.0.1", 0);
    unsigned total = 0, block = 0;
    if (bind(transfer, (struct sockaddr *)&local, sizeof(local)) ||
        connect(transfer, (struct sockaddr *)&peer, sizeof(peer))) goto done;
    for (unsigned attempt = 0; attempt < 12; ++attempt) {
        unsigned char ack[] = {0, 4, (unsigned char)(block / 256), (unsigned char)block};
        if (send(transfer, ack, sizeof(ack), 0) != sizeof(ack)) break;
        if (block && size < (ssize_t)sizeof(packet)) {
            close(transfer);
            if (!prompt(console)) { fputs("Scrdump non ha chiuso il comando\n", stderr); return 0; }
            if (total == 1086 && frame[0] == 'B' && frame[1] == 'M') return total;
            fprintf(stderr, "BMP inatteso (%u byte)\n", total);
            return 0;
        }
        size = recv(transfer, packet, sizeof(packet), 0);
        if (size < 4 || be16(packet) != 3 || be16(packet + 2) != block + 1 ||
            total + size - 4 > FRAME_MAX) break;
        memcpy(frame + total, packet + 4, (size_t)size - 4);
        total += (unsigned)size - 4;
        ++block;
    }
done:
    fprintf(stderr, "Trasferimento LCD interrotto dopo %u byte\n", total);
    close(transfer);
    return 0;
}

static int send_control(int console, unsigned control, unsigned physical_keys)
{
    static const char *const commands[] = {
        "uiusim handsfree", "uiusim hold", "uiusim mute", "uiusim conference",
        "uiusim transfer", "uiusim headset", "uiusim redial", "uiusim test 0xb5",
        "uiusim test 0xb4", "uiusim test 0x0", "uiusim test 0x1", "uiusim test 0x2",
        "uiusim test 0x3", "uiusim test 0x4", "uiusim test 0x5", "uiusim test 0x6",
        "uiusim test 0x7", "uiusim test 0x8", "uiusim test 0x9", "uiusim test 0xe",
        "uiusim test 0xf", "uiusim test 0xa4", "uiusim test 0xa6", "uiusim test 0xa7",
        "uiusim test 0xa8", "uiusim test 0xa5", "uiusim gain 0", "uiusim gain 1",
        NULL, NULL, NULL, NULL,
        "uiusim test 0xad", "uiusim test 0x61", "uiusim test 0xae", "uiusim test 0xaf",
        "uiusim test 0xa9"
    };
    unsigned char line[48];
    int size;
    if (control >= 64 && control < 64 + physical_keys) {
        unsigned slot = control - 64;
        unsigned samsung_key = slot < 14 ? 0x91 + slot : 0xc1 + slot - 14;
        size = snprintf((char *)line, sizeof(line), "uiusim test 0x%x\r\n", samsung_key);
    } else {
        if (control >= sizeof(commands) / sizeof(commands[0]) || !commands[control]) return 0;
        size = snprintf((char *)line, sizeof(line), "%s\r\n", commands[control]);
    }
    return size > 0 && (size_t)size < sizeof(line) &&
        send_all(console, line, (size_t)size) && prompt(console);
}

static int physical_jog(void)
{
    int fd = open("/dev/led0", O_RDWR);
    if (fd < 0) return -1;
    /* LCD firmware get_jogu_pos uses the read-only request 3 on both models. */
    int position = ioctl(fd, 3, 0);
    close(fd);
    return position >= 0 && position <= 2 ? position : -1;
}

static int jog_bridge_ready(void)
{
    int fd = open("/var/tmp/smt-ui-ready", O_RDONLY | O_NOFOLLOW);
    char content[20];
    if (fd < 0) return 0;
    ssize_t size = read(fd, content, sizeof(content) - 1);
    close(fd);
    if (size <= 0) return 0;
    content[size] = 0;
    long pid = strtol(content, NULL, 10);
    if (pid <= 1 || pid > 65535) return 0;
    char link[36], executable[80];
    snprintf(link, sizeof(link), "/proc/%ld/exe", pid);
    size = readlink(link, executable, sizeof(executable) - 1);
    if (size <= 0) return 0;
    executable[size] = 0;
    return !strcmp(executable, "/var/ggsvca_ipp") || !strcmp(executable, "/sbin/ggsvca_ipp");
}

static int set_jog(unsigned choice)
{
    if (choice == 31) return unlink(jog_state) == 0 || errno == ENOENT;
    int physical = physical_jog();
    if (physical < 0 || !jog_bridge_ready()) return 0;
    static const char staging[] = "/var/tmp/smt-ui-jog.next";
    int fd = open(staging, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
    if (fd < 0) return 0;
    unsigned char position[] = {(unsigned char)(choice - 28), (unsigned char)physical};
    int written = write(fd, position, sizeof(position)) == sizeof(position);
    close(fd);
    if (written && rename(staging, jog_state) == 0) return 1;
    unlink(staging);
    return 0;
}

/* Same encoded Basic credentials used by smt-httpd. Read each request to honor web password changes. */
static int read_web_auth(unsigned char *authorization)
{
    int fd = open(auth_path, O_RDONLY);
    if (fd < 0) return 0;
    ssize_t size = read(fd, authorization, AUTH_BYTES - 1);
    close(fd);
    if (size < 12 || size >= AUTH_BYTES - 1) return 0;
    while (size > 0 && (authorization[size - 1] == '\n' || authorization[size - 1] == '\r')) --size;
    return size >= 12 ? (int)size : 0;
}

static int sign_packet(const unsigned char *authorization, int auth_size,
                       const unsigned char *nonce, uint32_t sequence, unsigned direction,
                       const unsigned char *body, size_t size, unsigned char *tag)
{
    unsigned char input[NONCE_BYTES + 5 + FRAME_MAX + 3];
    memcpy(input, nonce, NONCE_BYTES);
    for (unsigned i = 0; i < 4; ++i)
        input[NONCE_BYTES + i] = (unsigned char)(sequence >> (24 - i * 8));
    input[NONCE_BYTES + 4] = (unsigned char)direction;
    memcpy(input + NONCE_BYTES + 5, body, size);
    unsigned int length = 0;
    return HMAC(EVP_sha256(), authorization, auth_size, input, NONCE_BYTES + 5 + size, tag, &length)
        && length == TAG_BYTES;
}

static int tags_match(const unsigned char *a, const unsigned char *b)
{
    unsigned difference = 0;
    for (unsigned i = 0; i < TAG_BYTES; ++i) difference |= a[i] ^ b[i];
    return difference == 0;
}

static unsigned read_key_labels(unsigned char *output, unsigned key_count)
{
    char labels[KEY_COUNT][LABEL_BYTES + 1] = {{0}};
    char line[256], label[LABEL_BYTES + 1] = {0};
    unsigned position = 0;
    int in_button = 0;
    int fd = open("/configs/sip/aom_0.conf", O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return 0;
    struct stat identity;
    if (fstat(fd, &identity) || !S_ISREG(identity.st_mode) || identity.st_size > 65536) {
        close(fd);
        return 0;
    }
    FILE *profile = fdopen(fd, "r");
    if (!profile) { close(fd); return 0; }
    while (fgets(line, sizeof(line), profile)) {
        char *field = line + strspn(line, " \t");
        size_t length = strcspn(field, "\r\n");
        if (!field[length] && !feof(profile)) {
            int next;
            while ((next = fgetc(profile)) != '\n' && next != EOF) { }
            continue;
        }
        while (length && (field[length - 1] == ' ' || field[length - 1] == '\t')) --length;
        field[length] = 0;
        if (*field == '[') {
            if (in_button && position) memcpy(labels[position - 1], label, sizeof(label));
            position = 0;
            label[0] = 0;
            in_button = !strncmp(field, "[Button_", 8);
            continue;
        }
        if (!in_button) continue;
        char *value = strchr(field, '=');
        if (!value) continue;
        char *name_end = value++;
        while (name_end > field && (name_end[-1] == ' ' || name_end[-1] == '\t')) --name_end;
        *name_end = 0;
        value += strspn(value, " \t");
        if (!strcmp(field, "Index")) {
            char *end;
            unsigned long number = strtoul(value, &end, 10);
            position = end != value && !*end && number <= key_count ? (unsigned)number : 0;
        } else if (!strcmp(field, "Display")) {
            size_t count = strlen(value);
            if (count >= 2 && value[0] == '"' && value[count - 1] == '"') { ++value; count -= 2; }
            if (count <= LABEL_BYTES) {
                memcpy(label, value, count);
                label[count] = 0;
            }
        }
    }
    if (in_button && position) memcpy(labels[position - 1], label, sizeof(label));
    fclose(profile);
    unsigned size = 0;
    for (unsigned index = 0; index < key_count; ++index) {
        size_t count = strlen(labels[index]);
        if (!count) continue;
        output[size++] = (unsigned char)(index + 1);
        output[size++] = (unsigned char)count;
        memcpy(output + size, labels[index], count);
        size += (unsigned)count;
    }
    return size;
}

static void session(int client, int tftp, int random, const char *model_tag, unsigned key_count,
                    unsigned physical_keys, int desi)
{
    int console = -1;
    unsigned char hello[4 + NONCE_BYTES] = {'S', 'M', 'T', '2'};
    unsigned char command[2 + TAG_BYTES], tag[TAG_BYTES];
    unsigned char reply[3 + FRAME_MAX + TAG_BYTES];
    unsigned char authorization[AUTH_BYTES];
    deadline(client, 12);
    /* A public model tag and a fresh 96-bit challenge keep the SMT2 greeting wire-compatible. */
    memcpy(hello + 4, model_tag, MODEL_TAG_BYTES);
    if (!read_all(random, hello + 4 + MODEL_TAG_BYTES, NONCE_BYTES - MODEL_TAG_BYTES) ||
        !send_all(client, hello, sizeof(hello))) return;
    for (uint32_t sequence = 0; sequence < UINT32_MAX; ++sequence) {
        if (!read_all(client, command, sizeof(command))) break;
        int auth_size = read_web_auth(authorization);
        if (!auth_size || !sign_packet(authorization, auth_size, hello + 4, sequence, 0,
                                       command, 2, tag) || !tags_match(command + 2, tag)) break;
        unsigned data_size = 0;
        reply[0] = 0;
        if (command[0] == 'P' && command[1] == 0) {
            reply[0] = 1;
        } else if (command[0] == 'I' && command[1] == 0) {
            data_size = read_key_labels(reply + 3, key_count);
            reply[0] = 1;
        } else if (command[0] == 'J' && command[1] == 0) {
            int position = physical_jog();
            if (position >= 0) {
                reply[0] = 1;
                reply[3] = (unsigned char)position;
                reply[4] = jog_bridge_ready();
                data_size = 2;
            }
        } else if (command[0] == 'K' && command[1] >= 28 && command[1] <= 31) {
            reply[0] = set_jog(command[1]);
        } else if (command[0] == 'L' && command[1] == 0) {
            int state = open("/var/tmp/smt-ui-led", O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
            if (state >= 0) {
                if (read_all(state, reply + 3, 128)) { reply[0] = 1; data_size = 128; }
                close(state);
            }
        } else if (command[0] == 'F' || (desi && command[0] == 'D') || command[0] == 'K') {
            if (console < 0) console = console_open();
            if (console >= 0) {
                if ((command[0] == 'F' || command[0] == 'D') && command[1] == 0) {
                    data_size = capture(console, tftp, reply + 3, command[0] == 'D');
                    reply[0] = data_size != 0;
                } else if (command[0] == 'K') {
                    reply[0] = send_control(console, command[1], physical_keys);
                }
                if (!reply[0]) { close(console); console = -1; }
            }
        }
        reply[1] = (unsigned char)(data_size / 256);
        reply[2] = (unsigned char)(data_size % 256);
        unsigned reply_size = data_size + 3;
        if (!sign_packet(authorization, auth_size, hello + 4, sequence, 1,
                         reply, reply_size, reply + reply_size) ||
            !send_all(client, reply, reply_size + TAG_BYTES)) break;
    }
    if (console >= 0) close(console);
}

int main(int argc, char **argv)
{
    if (argc != 3) { fprintf(stderr, "Uso: %s <IPv4 locale> <modello>\n", argv[0]); return 2; }
    const char *model_tag;
    unsigned key_count, physical_keys;
    int desi = 0;
    if (!strcmp(argv[2], "SMT-i5210S")) { model_tag = "521S"; key_count = physical_keys = 14; }
    else if (!strcmp(argv[2], "SMT-i5220S")) { model_tag = "522S"; key_count = physical_keys = 24; }
    else if (!strcmp(argv[2], "SMT-i5230")) { model_tag = "5230"; key_count = 24; physical_keys = 5; desi = 1; }
    else return 2;
    struct in_addr host;
    if (inet_pton(AF_INET, argv[1], &host) != 1 || host.s_addr == 0) return 2;
    signal(SIGPIPE, SIG_IGN);
    int random = open("/dev/urandom", O_RDONLY);
    int tftp = listener("127.0.0.1", 69, SOCK_DGRAM);
    int server = listener(argv[1], 8077, SOCK_STREAM);
    if (random < 0 || tftp < 0 || server < 0) { perror("smt-remote"); return 1; }
    deadline(tftp, 2);
    for (;;) {
        int client = accept(server, NULL, NULL);
        if (client < 0) { if (errno == EINTR) continue; return 1; }
        int immediate = 1;
        setsockopt(client, IPPROTO_TCP, TCP_NODELAY, &immediate, sizeof(immediate));
        session(client, tftp, random, model_tag, key_count, physical_keys, desi);
        close(client);
    }
}
