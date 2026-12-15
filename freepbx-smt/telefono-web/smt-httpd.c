/* Server CGI per Linux MIPS o32, senza dipendenze dalla libc del firmware. */
typedef unsigned int uint;
typedef unsigned char byte;

enum {
    SYS_EXIT = 4001, SYS_FORK = 4002, SYS_READ = 4003, SYS_WRITE = 4004,
    SYS_OPEN = 4005, SYS_CLOSE = 4006, SYS_WAITPID = 4007,
    SYS_UNLINK = 4010, SYS_EXECVE = 4011, SYS_LSEEK = 4019,
    SYS_GETPID = 4020, SYS_ALARM = 4027, SYS_DUP2 = 4063, SYS_SETSID = 4066,
    SYS_ACCEPT = 4168, SYS_BIND = 4169, SYS_CONNECT = 4170, SYS_LISTEN = 4174, SYS_SOCKET = 4183
};
enum { AF_INET = 2, MIPS_SOCK_DGRAM = 1, MIPS_SOCK_STREAM = 2 };
enum { MAX_CLIENTS = 4, WAIT_NOHANG = 1 };

struct ipv4_addr { unsigned short family; byte port[2], ip[4], padding[8]; };
enum { FORM_LIMIT = 16384, UPLOAD_LIMIT = 131072 };
static char header[8192], body[UPLOAD_LIMIT], authorization[112];
static const char cgi[] = "/var/tmp/smt-admin/www/cgi-bin/index.cgi";
static const char auth_path[] = "/configs/smt-admin-web/auth";

static int os(int number, long x, long y, long z)
{
    register long v0 __asm__("$2") = number;
    register long a0 __asm__("$4") = x;
    register long a1 __asm__("$5") = y;
    register long a2 __asm__("$6") = z;
    register long error __asm__("$7");
    __asm__ volatile ("syscall" : "+r"(v0), "=r"(error)
                      : "r"(a0), "r"(a1), "r"(a2) : "memory", "$3", "$8", "$9",
                        "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25");
    return error ? -(int)v0 : (int)v0;
}

static _Noreturn void exit_now(int status)
{
    os(SYS_EXIT, status, 0, 0);
    for (;;) {}
}

static uint length(const char *s)
{
    uint n = 0;
    while (s[n]) ++n;
    return n;
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static int begins(const char *s, const char *prefix)
{
    while (*prefix && *prefix == *s) { ++prefix; ++s; }
    return !*prefix;
}

static int header_name(const char *part, const char *name)
{
    while (*name) {
        int c = *part++;
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c != *name++) return 0;
    }
    return *part == ':';
}

static int send_data(int fd, const char *s, uint n)
{
    while (n) {
        int count = os(SYS_WRITE, fd, (long)s, n);
        if (count < 1) return 0;
        s += count; n -= count;
    }
    return 1;
}

static void reject(int fd, const char *response)
{
    send_data(fd, response, length(response));
    exit_now(0);
}

static void bad_request(int fd)
{
    reject(fd, "HTTP/1.0 400 Bad Request\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
}

static int number(const char *s, uint max)
{
    uint n = 0;
    if (!*s) return -1;
    for (; *s; ++s) {
        if (*s < '0' || *s > '9') return -1;
        n = n * 10 + (uint)(*s - '0');
        if (n > max) return -1;
    }
    return (int)n;
}

static int address(const char *s, byte *bytes)
{
    for (uint part = 0; part < 4; ++part) {
        uint n = 0, count = 0;
        while (*s >= '0' && *s <= '9') {
            n = n * 10 + (uint)(*s++ - '0');
            if (++count > 3 || n > 255) return 0;
        }
        if (!count || (part < 3 ? *s++ != '.' : *s != 0)) return 0;
        bytes[part] = (byte)n;
    }
    return 1;
}

static char *line_end(char *s)
{
    while (*s && *s != '\r') ++s;
    return *s == '\r' && s[1] == '\n' ? s : (char *)0;
}

static int open_body(int count)
{
    if (count == 0) return os(SYS_OPEN, (long)"/dev/null", 0, 0);
    char name[] = "/var/tmp/smt-admin/post.0000000000";
    uint pid = (uint)os(SYS_GETPID, 0, 0, 0);
    for (uint pos = sizeof(name)-2; pos >= sizeof(name)-11; --pos) {
        name[pos] = '0' + (char)(pid % 10);
        pid /= 10;
    }
    /* O_RDWR | O_CREAT | O_EXCL su MIPS. */
    int file = os(SYS_OPEN, (long)name, 0x502, 0600);
    if (file < 0) return -1;
    if (os(SYS_UNLINK, (long)name, 0, 0) < 0 ||
        !send_data(file, body, (uint)count) || os(SYS_LSEEK,file,0,0) < 0) {
        os(SYS_CLOSE,file,0,0);
        return -1;
    }
    return file;
}

static int read_authorization(void)
{
    int auth = os(SYS_OPEN,(long)auth_path,0,0);
    if (auth < 0) return 0;
    int n = os(SYS_READ,auth,(long)authorization,sizeof(authorization)-1);
    os(SYS_CLOSE,auth,0,0);
    if (n < 12 || n >= (int)sizeof(authorization)-1) return 0;
    while (n > 0 && (authorization[n-1]=='\n' || authorization[n-1]=='\r')) --n;
    authorization[n] = 0;
    return n >= 12;
}

static void serve(int socket)
{
    os(SYS_ALARM, 12, 0, 0);
    uint n = 0, body_start = 0;
    while (!body_start && n + 1 < sizeof(header)) {
        int received = os(SYS_READ, socket, (long)&header[n], sizeof(header)-n-1);
        if (received < 1) exit_now(0);
        uint end_of_read = n + (uint)received;
        for (; n < end_of_read; ++n) {
            char c = header[n];
            if ((unsigned char)c < 32 && c != '\r' && c != '\n' && c != '\t') bad_request(socket);
            if (n >= 3 && header[n-3]=='\r' && header[n-2]=='\n' &&
                header[n-1]=='\r' && c=='\n') {
                body_start = n+1;
                break;
            }
        }
        n = end_of_read;
    }
    if (!body_start) bad_request(socket);
    header[n] = 0;

    char *end = line_end(header);
    if (!end) bad_request(socket);
    *end = 0;
    int post = begins(header, "POST ");
    if (!post && !begins(header, "GET ")) bad_request(socket);
    char *path = header + (post ? 5 : 4), *version = path;
    while (*version && *version != ' ') ++version;
    if (*version != ' ') bad_request(socket);
    *version++ = 0;
    if (!same(version, "HTTP/1.1") && !same(version, "HTTP/1.0")) bad_request(socket);
    int public_get = !post && same(path, "/");
    char *query = "QUERY_STRING=";
    char log_query[] = "QUERY_STRING=log=00";
    const char log_prefix[] = "/cgi-bin/index.cgi?log=";
    if (!post && same(path, "/cgi-bin/index.cgi?download=keys")) query = "QUERY_STRING=download=keys";
    else if (!post && same(path, "/cgi-bin/index.cgi?download=backup")) query = "QUERY_STRING=download=backup";
    else if (!post && same(path, "/cgi-bin/index.cgi?download=yeastar-log")) query = "QUERY_STRING=download=yeastar-log";
    else if (!post && begins(path, log_prefix)) {
        int page = number(path + sizeof(log_prefix) - 1, 99);
        if (page < 0) bad_request(socket);
        log_query[sizeof(log_query) - 3] = '0' + (char)(page / 10);
        log_query[sizeof(log_query) - 2] = '0' + (char)(page % 10);
        query = log_query;
    }
    else if (!post && same(path, "/cgi-bin/index.cgi?edit=yeastar-received")) query = "QUERY_STRING=edit=yeastar-received";
    else if (!post && same(path, "/cgi-bin/index.cgi?edit=yeastar-local")) query = "QUERY_STRING=edit=yeastar-local";
    else if (post && same(path, "/cgi-bin/index.cgi?upload=keys")) query = "QUERY_STRING=upload=keys";
    else if (post && same(path, "/cgi-bin/index.cgi?upload=backup")) query = "QUERY_STRING=upload=backup";
    else if (post && same(path, "/cgi-bin/index.cgi?upload=yeastar-save")) query = "QUERY_STRING=upload=yeastar-save";
    else if (post && same(path, "/cgi-bin/index.cgi?upload=yeastar-apply")) query = "QUERY_STRING=upload=yeastar-apply";
    else if (!public_get && !same(path, "/cgi-bin/index.cgi"))
        reject(socket,"HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n");
    int upload = begins(query, "QUERY_STRING=upload=");
    const char *content_type = upload ? "application/octet-stream" : "application/x-www-form-urlencoded";
    char token[80] = "SMT_UPLOAD_TOKEN=";
    uint token_length = length(token);

    int auth_available = !public_get && read_authorization();
    int authenticated = 0, count = -1, form = 0;
    for (char *field = end + 2; *field != '\r'; field = end + 2) {
        end = line_end(field);
        if (!end) bad_request(socket);
        *end = 0;
        char *value = field;
        while (*value && *value != ':') ++value;
        if (*value++ != ':') bad_request(socket);
        while (*value == ' ' || *value == '\t') ++value;
        if (header_name(field,"authorization"))
            authenticated = auth_available && begins(value,"Basic ") && same(value+6,authorization);
        else if (header_name(field,"content-length")) {
            if (count != -1) bad_request(socket);
            count = number(value,upload ? UPLOAD_LIMIT : FORM_LIMIT);
            if (count < 0) bad_request(socket);
        } else if (header_name(field,"content-type"))
            form = same(value,content_type);
        else if (upload && header_name(field,"x-smt-token")) {
            if (token[token_length] || !*value) bad_request(socket);
            uint i = token_length;
            while (*value) {
                char c = *value++;
                if (i + 1 >= sizeof(token) || !((c >= '0' && c <= '9') ||
                    (c >= 'a' && c <= 'f') || c == '-')) bad_request(socket);
                token[i++] = c;
            }
            token[i] = 0;
        }
        else if (header_name(field,"transfer-encoding")) bad_request(socket);
    }
    if (!public_get && !authenticated)
        reject(socket,"HTTP/1.0 401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"Samsung\", charset=\"UTF-8\"\r\nContent-Length: 0\r\n\r\n");
    if (post ? (!form || count < 1) : count > 0) bad_request(socket);
    if (!post) count = 0;
    int position = 0;
    while (body_start < n && position < count) body[position++] = header[body_start++];
    while (position < count) {
        int read_count = os(SYS_READ,socket,(long)(body+position),count-position);
        if (read_count < 1) exit_now(0);
        position += read_count;
    }
    if (upload) {
        if (!token[token_length]) bad_request(socket);
        for (int i = 0; i < count; ++i) {
            unsigned char c = body[i];
            if ((c < 32 && c != '\t' && c != '\r' && c != '\n') || c == 127) bad_request(socket);
        }
    }
    int input = open_body(count);
    if (input < 0)
        reject(socket,"HTTP/1.0 500 Internal Server Error\r\nContent-Length: 0\r\n\r\n");
    char content_length[] = "CONTENT_LENGTH=000000";
    for (uint index = sizeof(content_length)-2; index >= 15; --index) {
        content_length[index] = '0' + (char)(count % 10);
        count /= 10;
    }
    char *args[] = { (char *)cgi, 0 };
    char *env[] = {
        "PATH=/bin:/sbin:/usr/bin", public_get ? "REMOTE_USER=" : "REMOTE_USER=admin",
        post ? "REQUEST_METHOD=POST" : "REQUEST_METHOD=GET",
        query, upload ? "CONTENT_TYPE=application/octet-stream" : "CONTENT_TYPE=application/x-www-form-urlencoded",
        content_length, token, 0
    };
    const char ok[] = "HTTP/1.0 200 OK\r\nConnection: close\r\n";
    if (!send_data(socket,ok,sizeof(ok)-1)) exit_now(0);
    os(SYS_DUP2,input,0,0);
    os(SYS_DUP2,socket,1,0);
    if (input > 2) os(SYS_CLOSE,input,0,0);
    if (socket > 2) os(SYS_CLOSE,socket,0,0);
    os(SYS_EXECVE,(long)cgi,(long)args,(long)env);
    exit_now(1);
}

static int sync_ntp(const char *port_text)
{
    int port = number(port_text, 65535);
    if (port < 1) return 2;
    struct ipv4_addr native = {AF_INET, {(byte)(port >> 8), (byte)port}, {127,0,0,1}, {0}};
    static const char update[] = "NTP/PROV ProvNtpInfoUpdate() ";
    int fd = os(SYS_SOCKET, AF_INET, MIPS_SOCK_DGRAM, 0);
    if (fd < 0) return 4;
    int connected = os(SYS_CONNECT, fd, (long)&native, sizeof(native));
    int sent = connected < 0 ? -1 : os(SYS_WRITE, fd, (long)update, sizeof(update)-1);
    os(SYS_CLOSE, fd, 0, 0);
    return sent == (int)sizeof(update)-1 ? 0 : 4;
}

void app_start(int argc, char **argv)
{
    static struct ipv4_addr listeners[] = {
        {AF_INET,{0,80},{0,0,0,0},{0}},
        {AF_INET,{0x1f,0x90},{0,0,0,0},{0}},
        {AF_INET,{0x1f,0x9b},{0,0,0,0},{0}}
    };
    if (argc != 3) exit_now(2);
    if (same(argv[1],"--sync-ntp")) exit_now(sync_ntp(argv[2]));
    struct ipv4_addr *local;
    if (same(argv[2],"80")) local=&listeners[0];
    else if (same(argv[2],"8080")) local=&listeners[1];
    else if (same(argv[2],"8091")) local=&listeners[2];
    else exit_now(2);
    if (!address(argv[1],local->ip)) exit_now(2);
    if (!read_authorization()) exit_now(3);
    int listen_fd = os(SYS_SOCKET,AF_INET,MIPS_SOCK_STREAM,0);
    if (listen_fd < 0 || os(SYS_BIND,listen_fd,(long)local,sizeof(*local)) < 0 ||
        os(SYS_LISTEN,listen_fd,8,0) < 0) exit_now(4);
    int daemon = os(SYS_FORK,0,0,0);
    if (daemon < 0) exit_now(5);
    if (daemon != 0) exit_now(0);
    os(SYS_SETSID,0,0,0);
    int active = 0;
    for (;;) {
        while (os(SYS_WAITPID,-1,0,WAIT_NOHANG) > 0) --active;
        if (active >= MAX_CLIENTS) {
            if (os(SYS_WAITPID,-1,0,0) > 0) --active;
            continue;
        }
        int socket = os(SYS_ACCEPT,listen_fd,0,0);
        if (socket < 0) continue;
        int child = os(SYS_FORK,0,0,0);
        if (child == 0) {
            os(SYS_CLOSE,listen_fd,0,0);
            serve(socket);
        }
        os(SYS_CLOSE,socket,0,0);
        if (child > 0) ++active;
    }
}

__asm__(".text\n"
        ".globl _start\n"
        "_start:\n"
        "lw $4, 0($sp)\n"
        "addiu $5, $sp, 4\n"
        "addiu $sp, $sp, -16\n"
        "jal app_start\n"
        "nop\n");
