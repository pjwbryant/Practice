/*
 * parseDNS.c — 手动构造 DNS 查询包，解析 A 记录
 * 使用公共 DNS：8.8.8.8:53（Google）
 *
 * 编译：gcc -o parseDNS parseDNS.c
 * 用法：./parseDNS <domain>
 *       ./parseDNS www.google.com
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>

#define DNS_SERVER  "8.8.8.8"
#define DNS_PORT    53
#define BUF_SIZE    512

/* ── DNS 报文头（12字节，RFC 1035）── */
typedef struct {
    uint16_t id;       /* 查询 ID */
    uint16_t flags;    /* 标志位 */
    uint16_t qdcount;  /* 问题数 */
    uint16_t ancount;  /* 回答数 */
    uint16_t nscount;  /* 授权数 */
    uint16_t arcount;  /* 附加数 */
} __attribute__((packed)) dns_header_t;

/* ── 问题区尾部（类型 + 类）── */
typedef struct {
    uint16_t qtype;
    uint16_t qclass;
} __attribute__((packed)) dns_question_tail_t;

/* ── 资源记录尾部 ── */
typedef struct {
    uint16_t type;
    uint16_t class;
    uint32_t ttl;
    uint16_t rdlength;
} __attribute__((packed)) dns_rr_tail_t;

/*
 * 将域名编码为 DNS 格式
 * "www.google.com" → \x03www\x06google\x03com\x00
 */
static int encode_domain(const char *domain, uint8_t *out) {
    int pos = 0;
    char tmp[256];
    strncpy(tmp, domain, sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = '\0';

    char *label = strtok(tmp, ".");
    while (label) {
        int len = (int)strlen(label);
        out[pos++] = (uint8_t)len;
        memcpy(out + pos, label, len);
        pos += len;
        label = strtok(NULL, ".");
    }
    out[pos++] = 0; /* 根标签，结束 */
    return pos;
}

/*
 * 跳过 DNS 压缩指针或普通标签，返回跳过后的位置
 * DNS 压缩：高两位为 11 时，低14位是偏移量
 */
static int skip_name(const uint8_t *buf, int pos, int buflen) {
    while (pos < buflen) {
        uint8_t len = buf[pos];
        if (len == 0) { pos++; break; }
        if ((len & 0xC0) == 0xC0) { pos += 2; break; } /* 压缩指针，占2字节 */
        pos += 1 + len;
    }
    return pos;
}

/*
 * 解析压缩名称，写入 out（仅用于打印，不影响主流程）
 */
static void decode_name(const uint8_t *buf, int pos, int buflen, char *out, int outlen) {
    int written = 0;
    int jumped  = 0;
    int max_jumps = 10;

    while (pos < buflen && max_jumps-- > 0) {
        uint8_t len = buf[pos];
        if (len == 0) break;
        if ((len & 0xC0) == 0xC0) {
            /* 压缩指针：跳转到偏移位置 */
            int offset = ((len & 0x3F) << 8) | buf[pos + 1];
            if (!jumped) pos += 2;
            pos    = offset;
            jumped = 1;
            continue;
        }
        pos++;
        if (written > 0 && written < outlen - 1) out[written++] = '.';
        int copy = (len < outlen - written - 1) ? len : outlen - written - 1;
        memcpy(out + written, buf + pos, copy);
        written += copy;
        pos     += len;
    }
    out[written] = '\0';
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <domain>\n", argv[0]);
        fprintf(stderr, "Example: %s www.google.com\n", argv[0]);
        return 1;
    }
    const char *domain = argv[1];

    /* ── 构造 DNS 查询包 ── */
    uint8_t pkt[BUF_SIZE] = {0};
    int pos = 0;

    dns_header_t *hdr = (dns_header_t *)pkt;
    hdr->id      = htons(0x1234);   /* 随意的查询 ID */
    hdr->flags   = htons(0x0100);   /* QR=0(查询), RD=1(递归) */
    hdr->qdcount = htons(1);        /* 1 个问题 */
    pos += sizeof(dns_header_t);

    /* 编码域名 */
    pos += encode_domain(domain, pkt + pos);

    /* 问题类型：A记录(1)，类：IN(1) */
    dns_question_tail_t *qt = (dns_question_tail_t *)(pkt + pos);
    qt->qtype  = htons(1);  /* A 记录 */
    qt->qclass = htons(1);  /* IN */
    pos += sizeof(dns_question_tail_t);

    /* ── 发送 UDP 到 8.8.8.8:53 ── */
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) { perror("socket"); return 1; }

    struct timeval tv = { .tv_sec = 5, .tv_usec = 0 };
    setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct sockaddr_in server = {0};
    server.sin_family      = AF_INET;
    server.sin_port        = htons(DNS_PORT);
    server.sin_addr.s_addr = inet_addr(DNS_SERVER);

    /* connect 后可直接 send/recv，VMware 下更可靠 */
    if (connect(sockfd, (struct sockaddr *)&server, sizeof(server)) < 0) {
        perror("connect"); close(sockfd); return 1;
    }

    printf("Querying %s for A records of [%s] ...\n\n", DNS_SERVER, domain);

    if (send(sockfd, pkt, pos, 0) < 0) {
        perror("send"); close(sockfd); return 1;
    }

    /* ── 接收响应 ── */
    uint8_t resp[BUF_SIZE] = {0};
    ssize_t rlen = recv(sockfd, resp, sizeof(resp), 0);
    close(sockfd);

    if (rlen < 0) { perror("recvfrom (timeout?)"); return 1; }

    /* ── 解析响应头 ── */
    dns_header_t *rhdr = (dns_header_t *)resp;
    int ancount = ntohs(rhdr->ancount);
    int rpos    = sizeof(dns_header_t);

    printf("Response: id=0x%04x  flags=0x%04x  answers=%d\n\n",
           ntohs(rhdr->id), ntohs(rhdr->flags), ancount);

    /* 跳过问题区 */
    int qdcount = ntohs(rhdr->qdcount);
    for (int i = 0; i < qdcount; i++) {
        rpos = skip_name(resp, rpos, (int)rlen);
        rpos += sizeof(dns_question_tail_t);
    }

    /* ── 解析回答区 ── */
    int found = 0;
    for (int i = 0; i < ancount && rpos < (int)rlen; i++) {
        /* 解析资源记录名称（可能是压缩指针） */
        char rname[256] = {0};
        decode_name(resp, rpos, (int)rlen, rname, sizeof(rname));
        rpos = skip_name(resp, rpos, (int)rlen);

        if (rpos + (int)sizeof(dns_rr_tail_t) > (int)rlen) break;
        dns_rr_tail_t *rr = (dns_rr_tail_t *)(resp + rpos);
        rpos += sizeof(dns_rr_tail_t);

        uint16_t type     = ntohs(rr->type);
        uint32_t ttl      = ntohl(rr->ttl);
        uint16_t rdlength = ntohs(rr->rdlength);

        if (type == 1 && rdlength == 4) {
            /* A 记录：4字节 IPv4 地址 */
            char ip[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, resp + rpos, ip, sizeof(ip));
            printf("  A  %-30s  TTL=%-6u  %s\n", rname[0] ? rname : domain, ttl, ip);
            found++;
        } else if (type == 5) {
            /* CNAME 记录 */
            char cname[256] = {0};
            decode_name(resp, rpos, (int)rlen, cname, sizeof(cname));
            printf("  CNAME  %-26s  TTL=%-6u  → %s\n", rname[0] ? rname : domain, ttl, cname);
        }

        rpos += rdlength;
    }

    if (!found) printf("  (no A records found)\n");
    printf("\n");
    return 0;
}
