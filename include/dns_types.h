/*     DNS Definitions     */

#ifndef DNS_TYPES_H
#define DNS_TYPES_H

#define BUFFER_SIZE 512 // https://tools.ietf.org/html/rfc1035  (Section 4.2.1)
#define MAX_LINE_LENGTH 1000
#define MAX_PROVIDER_NAME 30
#define MAX_IP_LENGTH 16
#define MAX_HOSTNAME_LENGTH 100
#define MAX_ATTEMPTS 3
#define DNS_PORT 53
#define QTYPE_SIZE 2
#define QCLASS_SIZE 2

typedef struct {
    // DNS Message (Header Section)
    // See: https://datatracker.ietf.org/doc/html/rfc1035#section-4.1.1
    // 
    // Header section is 12 bytes
    //

    unsigned short id;          // identification number
    unsigned short flags;       // flags (qr, opcode, aa, tc, etc.)
    unsigned short qd_count;    // number of entries in question section
    unsigned short an_count;    // number of resource records in answer
    unsigned short ns_count;    // number of name server resource records in authority records section
    unsigned short ar_count;    // number of resource records in additional records section
} DNS_HEADER;

typedef struct {

    // DNS Message (Question Section)
    // See: https://datatracker.ietf.org/doc/html/rfc1035#section-4.1.2
    // 
    // Question section is 8 bytes
    //
    unsigned char *qname;
    unsigned char qtype[QTYPE_SIZE];
    unsigned char qclass[QCLASS_SIZE];

} DNS_QUESTION;

typedef struct {
    size_t size;
    unsigned char *message;
} Packet;

// Struct for CLI flags
typedef struct {
    bool verbose;
    bool help;
    char *output;
    char *resolver_list;
} Options;

#endif
