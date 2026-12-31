/* TCPIP.386 - TCP/IP for a TurboDOS 86 PC SMP machine, with lwIP.
 *
 *   TCPIP [config file]          (default A:TCPIP.CFG)
 *
 * It claims the virtio-net card (INT 0x30 functions 242-244 of MON32) and takes
 * over its AP: it halts the CPU while there is nothing to do. It answers ARP and
 * ping. With a TELNET line in the config file it is a Telnet server for the
 * consoles of other APs (telnet.c, session.c), with an FTP line an FTP server for the files
 * of all drives (ftp.c, files.c), both for the users in A:USERID.SYS (users.c).
 * With an AGENT line it is the QEMU guest agent for Proxmox (agent.c, qga.c). Q ends it.
 *
 * With TCPIPS defined this is TCPIPS.386, for a Pentium or later: the same and
 * with an SSH line an SSH server for the same consoles and users as Telnet (ssh.c), with
 * an SFTP line for the same files as FTP too (sftp.c), with
 * its random numbers (random.c) and host key (hostkey.c). Its config file is A:TCPIPS.CFG.
 */
#include <stdbool.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "agent.h"
#include "ftp.h"
#include "hooks.h"
#include "session.h"
#include "tdos386.h"
#include "telnet.h"
#include "users.h"
#include "zone.h"
#include "lwip/etharp.h"
#include "lwip/init.h"
#include "lwip/ip4_frag.h"
#include "lwip/netif.h"
#include "lwip/stats.h"
#include "lwip/timeouts.h"
#include "netif/ethernet.h"
#ifdef TCPIPS
#include "cpu.h"
#include "exec.h"
#include "files.h"
#include "hostkey.h"
#include "keys.h"
#include "random.h"
#include "sftp.h"
#include "ssh.h"
#include "test.h"
#define CONFIG "A:TCPIPS.CFG"
#define CONFIG_WORDS "expected ADDRESS, MASK, GATEWAY, SSH, SFTP, EXEC, TELNET, FTP, USERS, HOSTKEY, SEED, AUTHKEYS, ATTENTION, TIMEZONE or AGENT"
#else
#define CONFIG "A:TCPIP.CFG"
#define CONFIG_WORDS "expected ADDRESS, MASK, GATEWAY, TELNET, FTP, USERS, ATTENTION, TIMEZONE or AGENT"
#endif

#define C_READ 1
#define C_STAT 11
#define KEY_MS 100              /* look for a key at least this often */

static tdos_net_t net;
static uint8_t frame[NET_MAXF];
static struct netif card;
static unsigned lost;           /* frames the driver did not take */
static u32_t longest;           /* ms that we waited for it to take one */

static int control(uint32_t op)
{
    net.op = op;
    return (int)tdos_bdos(TDOS_NET_CTL, (uint32_t)&net);
}

/* lwIP's clock */
u32_t sys_now(void)
{
    control(0);
    return net.ms;
}

/* ---- the card ----------------------------------------------------------- */

static err_t card_output(struct netif *nif, struct pbuf *p)
{
    tdos_netio_t io = {0};
    int r;
    u32_t start = sys_now(), waited;

    (void)nif;
    if (p->tot_len > sizeof(frame)) return ERR_IF;
    io.buf = (uint32_t)frame;
    io.len = pbuf_copy_partial(p, frame, p->tot_len, 0);
    /* The master can be busy for some hundred ms (disk, PCSRESET, many CPUs).
     * Nothing goes in or out without it, so waiting costs nothing. */
    do {
        r = (int)tdos_bdos(TDOS_NET_SEND, (uint32_t)&io);
        waited = sys_now() - start;
    } while (r == NET_EFULL && waited <= 1000);
    if (waited > longest) longest = waited;
    if (r == 0) return ERR_OK;
    lost++;
    return ERR_IF;
}

static err_t card_init(struct netif *nif)
{
    nif->name[0] = 'e';
    nif->name[1] = 'n';
    nif->output = etharp_output;
    nif->linkoutput = card_output;
    nif->mtu = 1500;
    nif->hwaddr_len = 6;
    memcpy(nif->hwaddr, net.mac, 6);
    nif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_ETHERNET | NETIF_FLAG_LINK_UP;
    return ERR_OK;
}

/* Pass one frame to lwIP; wait: halt until there may be one. False: none. */
static bool card_input(bool wait)
{
    tdos_netio_t io = {0};
    int len;
    struct pbuf *p;

    io.buf = (uint32_t)frame;
    io.len = sizeof(frame);
    io.wait = wait;
    len = (int)tdos_bdos(TDOS_NET_RECV, (uint32_t)&io);
    if (len < 0) {
        printf("TCPIP: receive failed (%d)\n", len);
#ifdef TCPIPS
        ssh_forget();
#endif
        exit(1);
    }
    if (len == 0) return false;
#ifdef TCPIPS
    random_event(EVENT_CARD);
#endif
    p = pbuf_alloc(PBUF_RAW, (u16_t)len, PBUF_POOL);
    if (p == NULL) return true;                 /* counted by lwIP */
    pbuf_take(p, frame, (u16_t)len);
    memset(frame, 0, (size_t)len);              /* it can have a password in it */
    if (card.input(p, &card) != ERR_OK) pbuf_free(p);
    return true;
}

/* ---- TCP ----------------------------------------------------------------- */

/* lwIP remembers a connection for two minutes after its end (TIME_WAIT) and lets
 * no new one with the same ports come about meanwhile. The data ports of FTP are
 * fixed, so the client's port alone must differ, and with thousands of transfers
 * it does not. So a new connection ends that wait, as RFC 1122 (4.2.2.13) allows.
 * This SYN is dropped, and the client sends it again after a second. */
err_t on_tcp_segment(struct tcp_pcb *pcb, const struct tcp_hdr *header)
{
    if (pcb == NULL || pcb->state != TIME_WAIT || (TCPH_FLAGS(header) & (TCP_SYN | TCP_RST | TCP_ACK)) != TCP_SYN) return ERR_OK;
    tcp_abort(pcb);
    return ERR_ABRT;
}

/* ---- TCPIP.CFG ----------------------------------------------------------- */

static ip4_addr_t address, mask, gateway;
static uint32_t telnet_aps;     /* TELNET: bit k = AP k */
static bool ftp;                /* FTP */
static u16_t ftp_port = FTP_DATA_PORT;
static ip4_addr_t ftp_address;
static char users[16] = "A:USERID.SYS";         /* USERS */
static bool zoned;                              /* TIMEZONE */
static int attention = -1;                      /* ATTENTION: 0 = OFF, -1 = not told */
#ifdef TCPIPS
static char seed[16], hostkey[16];              /* SEED, HOSTKEY */
static uint32_t ssh_aps;                        /* SSH: bit k = AP k */
static uint32_t exec_aps;                       /* EXEC: bit k = AP k */
static bool sftp;                               /* SFTP */
static u16_t ssh_port;                          /* of both, 0 = not told */
#endif

static void bad_config(const char *file, int line, const char *why)
{
    if (line) printf("TCPIP: %s line %d: %s\n", file, line, why);
    else printf("TCPIP: %s: %s\n", file, why);
    exit(1);
}

/* "a.b.c.d", all four numbers. (ip4addr_aton also takes "10" and "0x7F.1".) */
static bool dotted(const char *s, ip4_addr_t *out)
{
    u32_t v = 0;
    for (int part = 0; part < 4; part++) {
        int n = 0, digits = 0;
        while (*s >= '0' && *s <= '9' && digits < 3) { n = n * 10 + (*s++ - '0'); digits++; }
        if (digits == 0 || n > 255 || *s != (part < 3 ? '.' : '\0')) return false;
        v = v << 8 | (u32_t)n;
        s++;
    }
    ip4_addr_set_u32(out, lwip_htonl(v));
    return true;
}

/* Skip characters that are in set (or are not); the end of s always stops it */
static char *skip(char *s, const char *set, bool in)
{
    while (*s && (strchr(set, *s) != NULL) == in) s++;
    return s;
}

/* An AP number, or 0 */
static int ap_number(const char *s)
{
    int n = 0;
    while (*s >= '0' && *s <= '9' && n < 100) n = n * 10 + (*s++ - '0');
    return *s == '\0' && n <= TDOS_CON_MAX ? n : 0;
}

/* Add these to the APs. False: one is not an AP number, or is there already. */
static bool ap_numbers(char **word, int n, uint32_t *aps)
{
    for (int i = 0; i < n; i++) {
        int ap = ap_number(word[i]);
        if (ap == 0 || (*aps & 1u << ap)) return false;
        *aps |= 1u << ap;
    }
    return true;
}

/* A port from 1024 to 65534 (FTP uses the next one too), or 0 */
static u16_t port_number(const char *s)
{
    u32_t n = 0;
    while (*s >= '0' && *s <= '9' && n < 65535) n = n * 10 + (u32_t)(*s++ - '0');
    return *s == '\0' && n >= 1024 && n < 65535 ? (u16_t)n : 0;
}

/* A control character like ^S, or 0. Not Return: a command that starts with D would
 * disconnect. */
static int control_key(const char *s)
{
    int c;
    if (s[0] != '^' || s[1] == '\0' || s[2] != '\0') return 0;
    c = toupper((unsigned char)s[1]) - '@';
    return c >= 1 && c < ' ' && c != '\r' ? c : 0;
}

#ifdef TCPIPS
/* The port of SSH and SFTP, from either line. False: s is a port, but not the same. */
static bool same_port(const char *s, u16_t *port)
{
    *port = strcmp(s, "22") ? port_number(s) : 22;
    if (*port == 0) return true;
    if (ssh_port != 0 && ssh_port != *port) return false;
    ssh_port = *port;
    return true;
}
#endif

static void read_config(const char *file)
{
    char buf[128];
    int line = 0;
    u32_t a, m, g;
    FILE *f = fopen(file, "r");

    if (f == NULL) bad_config(file, 0, "cannot open");
    while (fgets(buf, sizeof(buf), f)) {
        char *word[TDOS_CON_MAX + 3] = {0}, *s = buf;
        int n = 0;
        line++;
        *skip(s, ";\x1a", false) = '\0';           /* comment, end of a CP/M file */
        while (n < TDOS_CON_MAX + 3) {
            s = skip(s, " \t\r\n=", true);
            if (*s == '\0') break;
            word[n++] = s;
            s = skip(s, " \t\r\n=", false);
            if (*s) *s++ = '\0';
        }
        if (n == 0) continue;
        if (!strcasecmp(word[0], "TELNET")) {
            if (!ap_numbers(word + 1, n - 1, &telnet_aps)) n = 0;
            if (n < 2) bad_config(file, line, "expected AP numbers like TELNET 2 3");
            continue;
        }
        if (!strcasecmp(word[0], "FTP")) {
            ftp = true;
            if ((n > 1 && (ftp_port = port_number(word[1])) == 0) || (n > 2 && !dotted(word[2], &ftp_address)) || n > 3)
                bad_config(file, line, "expected FTP, or like FTP 50021 192.168.0.36");
            continue;
        }
        if (!strcasecmp(word[0], "USERS")) {
            if (n != 2 || !users_file(word[1])) bad_config(file, line, "expected one file like A:USERID.SYS");
            strcpy(users, word[1]);
            continue;
        }
        if (!strcasecmp(word[0], "TIMEZONE")) {
            if (n < 2 || n > 3 || !zone_set(word[1], word[2])) bad_config(file, line, "expected hours from UTC like TIMEZONE -5, and US or EU for summer time");
            zoned = true;
            continue;
        }
        if (!strcasecmp(word[0], "ATTENTION")) {
            bool off = n == 2 && !strcasecmp(word[1], "OFF");
            int go_on = n == 3 ? control_key(word[2]) : 0x11;
            attention = n == 2 || n == 3 ? control_key(word[1]) : 0;
            if (!off && (attention == 0 || go_on == 0 || go_on == attention))
                bad_config(file, line, "expected ATNCHR of the APs like ATTENTION ^S, or with RESCHR like ATTENTION ^S ^Q, or OFF");
            session_attention((uint8_t)attention, (uint8_t)go_on);
            continue;
        }
        if (!strcasecmp(word[0], "AGENT")) {
            if (n != 2 || !agent_port(word[1])) bad_config(file, line, "expected one port like AGENT COM1");
            continue;
        }
#ifdef TCPIPS
        if (!strcasecmp(word[0], "EXEC")) {
            if (n < 2 || !ap_numbers(word + 1, n - 1, &exec_aps)) bad_config(file, line, "expected AP numbers like EXEC 3");
            continue;
        }
        if (!strcasecmp(word[0], "SSH")) {
            u16_t port = 0;
            int r;
            if (n > 1 && !same_port(word[1], &port)) bad_config(file, line, "SSH and SFTP have the same port");
            r = port != 0 ? 2 : 1;
            if (n > r && !ap_numbers(word + r, n - r, &ssh_aps)) n = 0;
            if (n < (port != 0 ? 3 : 2)) bad_config(file, line, "expected AP numbers like SSH 2 3, or with a port like SSH 2222 2 3");
            continue;
        }
        if (!strcasecmp(word[0], "SFTP")) {
            u16_t port = 22;
            sftp = true;
            if (n > 1 && !same_port(word[1], &port)) bad_config(file, line, "SSH and SFTP have the same port");
            if (n > 2 || port == 0) bad_config(file, line, "expected SFTP, or with a port like SFTP 2222");
            continue;
        }
        if (!strcasecmp(word[0], "SEED") || !strcasecmp(word[0], "HOSTKEY")) {
            bool key = strcasecmp(word[0], "SEED") != 0;
            char *to = key ? hostkey : seed;
            int r = n == 2 && *to == '\0' ? file_secret(key ? FILE_KEY : FILE_SEED, word[1]) : FILE_NAME;
            if (r == FILE_EXISTS) bad_config(file, line, "SEED and HOSTKEY must be two files");
            if (r != FILE_OK) bad_config(file, line, "expected one file like B:TCPIPS.KEY, without a directory");
            strcpy(to, word[1]);
            continue;
        }
        if (!strcasecmp(word[0], "AUTHKEYS")) {
            if (n != 2 || keys_on() || !keys_file(word[1])) bad_config(file, line, "expected one file like A:AUTHKEYS.TXT");
            continue;
        }
#ifdef TCPIPS_TEST
        if (!strcasecmp(word[0], "TEST")) {
            if (n != 3 || !test_config(word[1], word[2])) bad_config(file, line, "what test?");
            continue;
        }
#endif
#endif
        ip4_addr_t *to = !strcasecmp(word[0], "ADDRESS") ? &address
                       : !strcasecmp(word[0], "MASK") ? &mask
                       : !strcasecmp(word[0], "GATEWAY") ? &gateway : NULL;
        if (to == NULL) bad_config(file, line, CONFIG_WORDS);
        if (n != 2 || !dotted(word[1], to)) bad_config(file, line, "expected one address like 192.168.0.36");
    }
    fclose(f);
#ifdef TCPIPS
    if (ssh_port == 0) ssh_port = 22;
    if (ftp && (ssh_aps != 0 || exec_aps != 0 || sftp) && (ssh_port == ftp_port || ssh_port == ftp_port + 1))
        bad_config(file, 0, "SSH has a port of the FTP data");
#endif

    a = lwip_ntohl(ip4_addr_get_u32(&address));
    m = lwip_ntohl(ip4_addr_get_u32(&mask));
    g = lwip_ntohl(ip4_addr_get_u32(&gateway));
    if (a == 0 || m == 0) bad_config(file, 0, "ADDRESS and MASK are needed");
    if ((~m & (~m + 1)) != 0 || ~m < 3) bad_config(file, 0, "MASK is not a network mask");
    if ((a & ~m) == 0 || (a & ~m) == ~m || (a >> 24) == 127 || (a >> 28) >= 14)
        bad_config(file, 0, "ADDRESS cannot be used by a machine");
    if (g != 0 && ((g ^ a) & m) != 0) bad_config(file, 0, "GATEWAY is not in the network of ADDRESS");
}

/* -------------------------------------------------------------------------- */

static void counts(void)
{
    control(0);
    printf("TCPIP: card received %u, dropped %u, sent %u, not sent %u, longest wait %u ms\n",
           net.received, net.dropped, net.sent, lost, (unsigned)longest);
    printf("TCPIP: ping received %u, answered %u, bad checksum %u, no buffer %u\n",
           (unsigned)lwip_stats.icmp.recv, (unsigned)lwip_stats.icmp.xmit,
           (unsigned)(lwip_stats.icmp.chkerr + lwip_stats.ip.chkerr),
           (unsigned)lwip_stats.memp[MEMP_PBUF_POOL]->err);
    telnet_counts();
#ifdef TCPIPS
    ssh_counts();
    sessions_counts(telnet_aps | ssh_aps);
#else
    sessions_counts(telnet_aps);
#endif
    ftp_counts();
    agent_counts();
#ifdef TCPIPS
    random_counts();
    hostkey_counts();
#endif
}

/* Is there a file of users? Without one a server stays off. */
static bool have_users(const char *server)
{
    char nobody[USER_MAX + 1] = "";
    bool privileged;
    int r;

    users_file(users);
    r = users_check(nobody, "", &privileged);
    if (r != USERS_NOFILE && r != USERS_NONE) return true;
    printf("TCPIP: %s is OFF: %s %s\n", server, users,
           r == USERS_NOFILE ? "cannot be read or is over 16 KB"
                             : "has no right line (userid,password,0)");
    return false;
}

/* Take the AP that we run on out of the list. False: there is nothing to start. */
static bool have_aps(const char *server, uint32_t *aps)
{
    tdos_con_t con = {0};

    if (*aps == 0) return false;
    con.ap = 1;                                 /* status: only to learn our own AP */
    tdos_bdos(TDOS_CON_CTL, (uint32_t)&con);
    if (*aps & 1u << con.self) {
        printf("TCPIP: %s cannot use AP %u, TCPIP runs on it\n", server, con.self);
        *aps &= ~(1u << con.self);
    }
    if (*aps != 0 && have_users(server)) return true;
    *aps = 0;
    return false;
}

static void started(const char *server, unsigned port, uint32_t aps)
{
    printf("TCPIP: %s on port %u for the users in %s, AP", server, port, users);
    for (int ap = 1; ap <= TDOS_CON_MAX; ap++) if (aps & 1u << ap) printf(" %d", ap);
    printf("\n");
}

static void start_telnet(void)
{
    if (!have_aps("Telnet", &telnet_aps)) return;
    if (telnet_start(telnet_aps)) started("Telnet", 23, telnet_aps);
    else {
        printf("TCPIP: cannot start Telnet\n");
        telnet_aps = 0;
    }
}

#ifdef TCPIPS
static void start_ssh(void)
{
    const char *name = ssh_aps != 0 ? sftp ? "SSH with SFTP" : "SSH" : sftp ? "SFTP" : "EXEC";
    bool shell = have_aps("SSH", &ssh_aps), run = have_aps("EXEC", &exec_aps);

    if (sftp && !shell && !run) sftp = have_users("SFTP");
    if (!shell && !run && !sftp) return;
    if (hostkey[0] == '\0') printf("TCPIP: %s is OFF: it needs a HOSTKEY line\n", name);
    else if (!ssh_start(ssh_port, ssh_aps, sftp)) printf("TCPIP: cannot start %s\n", name);
    else {
        if (shell) started("SSH", ssh_port, ssh_aps);
        if (run) started("commands over SSH", ssh_port, exec_aps);
        if (sftp) printf("TCPIP: SFTP on port %u for the users in %s, %u at once\n", ssh_port, users, SFTP_USERS);
        if (keys_on()) keys_show();
        exec_start(exec_aps);
        return;
    }
    ssh_aps = exec_aps = 0;
    sftp = false;
}
#endif

static void start_ftp(void)
{
    if (!ftp || !have_users("FTP")) return;
    if (!ftp_start(ftp_port, &ftp_address)) printf("TCPIP: cannot start FTP\n");
    else printf("TCPIP: FTP on port 21 for the users in %s, data on ports %u and %u\n", users, ftp_port, ftp_port + 1u);
}

int main(int argc, char **argv)
{
    char text[3][IP4ADDR_STRLEN_MAX];
    u32_t looked;
    bool off = false;                           /* then end the machine too */
    bool busy = false;                          /* a server has more to do: do not halt */
    int r;

#ifdef TCPIPS
    const char *lacks;
#ifdef TCPIPS_TEST
    printf(TEST_BANNER "\n");
    if (argc > 2) test_argument(argv[2]);
#endif
    lacks = cpu_check();                        /* first of all */
    if (lacks != NULL) {
        printf("TCPIPS: this CPU %s. TCPIPS needs a Pentium or later.\n"
               "TCPIPS: use TCPIP.386 here: it has Telnet and FTP and runs on any 386.\n", lacks);
        return 1;
    }
#endif
    read_config(argc > 1 ? argv[1] : CONFIG);
    r = control(1);
    if (r == NET_ENONE) printf("TCPIP: no virtio-net card (or a PXE boot)\n");
    else if (r == NET_EBUSY) printf("TCPIP: AP %u already uses the card\n", net.owner);
    else if (r != 0) printf("TCPIP: cannot use the card (%d)\n", r);
    if (r != 0) return 1;

    lwip_init();
    netif_add(&card, &address, &mask, &gateway, NULL, card_init, ethernet_input);
    netif_set_default(&card);
    netif_set_up(&card);                        /* announces the address (ARP) */

    ip4addr_ntoa_r(&address, text[0], sizeof(text[0]));
    ip4addr_ntoa_r(&mask, text[1], sizeof(text[1]));
    ip4addr_ntoa_r(&gateway, text[2], sizeof(text[2]));
    printf("TCPIP: address %s mask %s gateway %s\n", text[0], text[1],
           ip4_addr_isany_val(gateway) ? "none" : text[2]);
    if (zoned) { printf("TCPIP: time zone "); zone_print(); printf("\n"); }
    if (attention > 0) printf("TCPIP: Ctrl-%c D disconnects from an AP\n", attention + '@');
    if (attention == 0) printf("TCPIP: no key disconnects from an AP\n");
    start_telnet();
    start_ftp();
#ifdef TCPIPS
    start_ssh();                                /* before anything else uses wolfSSL */
    random_start(seed[0] != '\0', net.mac, argc > 1 ? argv[1] : CONFIG);
    if (hostkey[0] != '\0') hostkey_start(hostkey, ssh_aps != 0 || exec_aps != 0 || sftp ? ssh_hostkey : NULL);
#endif
    agent_start(net.mac, &address, &mask);
    printf("TCPIP: ready, Q ends it, S shows counts\n");

    looked = sys_now();
    for (;;) {
        bool got = card_input(!busy);
        u32_t now = sys_now();
        sys_check_timeouts();
        busy = telnet_poll();
#ifdef TCPIPS
        if (ssh_poll()) busy = true;
#endif
        if (sessions_poll()) busy = true;
        if (ftp_poll()) busy = true;
        if (agent_poll()) busy = true;
        if (agent_stops_machine()) { off = true; break; }
#ifdef TCPIPS
        if (random_poll()) busy = true;
        hostkey_poll();
#endif
        if ((got || busy) && now - looked < KEY_MS) continue;
        looked = now;
        if ((tdos_bdos(C_STAT, 0) & 0xFFu) == 0) continue;
        r = (int)(tdos_bdos(C_READ, 0) & 0xDFu);
#ifdef TCPIPS
        random_event(EVENT_KEY);
#endif
        printf("\n");
        if (r == 'S') counts();
        if (r == 'Q') break;
    }
    counts();
    telnet_stop();
#ifdef TCPIPS
    ssh_stop();
#endif
    sessions_stop();
    ftp_stop();
#ifdef TCPIPS
    random_stop();
#endif
    for (looked = sys_now(); sys_now() - looked < 500; sys_check_timeouts()) card_input(true);
    if (off) agent_stop_machine();
    control(2);
    return 0;
}
