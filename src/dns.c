#include <stdio.h>
#include <sys/socket.h>
#include <string.h>
#include <stdlib.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <sys/time.h>
#include <stdbool.h>
#include <time.h>
#include <limits.h>
#include <getopt.h>
#include "../include/dns_types.h"

const char *host = "google.com";
struct sockaddr_in server;
int socket_fd;

/*      Helper Functions    */
void setQType(DNS_QUESTION *question, unsigned char *type_data) { 
    memcpy(question->qtype, type_data, QTYPE_SIZE);
}
void setQClass(DNS_QUESTION *question, unsigned char *class_data) {
    
    memcpy(question->qclass, class_data, QCLASS_SIZE);
}
void freeDNSQuestion(DNS_QUESTION *question) {
    if (question->qname != NULL) {
        free(question->qname);
        question->qname = NULL;
    }
}
void freeDNSPacketMessage(Packet *DNSMessage) {
    if (DNSMessage->message != NULL) {
        free(DNSMessage->message);
        DNSMessage->message = NULL;
    }
}


void getIP(char *string, char buf[], int len) {

    int i;

    for(i = 0; i < strlen(string); i++) {
        if(string[i] != ',') {
            buf[i] = string[i];
        } else {
            buf[i] = '\0';
            return;
        }
    }
}
void getProviderName(char *string, char buf[], int len) {

    // proivder is the second item in the comma delimited line
    int i, j, count = 0;

    //TODO: ERROR HANDELING
    for(i = 0; i < strlen(string); i++) {
        if(string[i] == ',') {
            j = 0;
            i++;
            while(string[i] != ',') {
                buf[j] = string[i];
                j++;
                i++;
            }
            buf[j] = '\0';
            return;
        }
    }
}
void copyToBuffer(char *string, char buf[]) {

    //TODO: Handle null strings

    int i = 0;
    int str_len = strlen(string);

    while(i < str_len) {
        buf[i] = string[i];
        i++;
    }    
}


/*      Timing Functions     */
// Calculate time difference in milliseconds
double time_diff_ms(struct timeval *start, struct timeval *end) {

    double diff = (end->tv_sec - start->tv_sec) * 1000.0 + (end->tv_usec - start->tv_usec) / 1000.0;
    return diff;
}
// Send request and measure time
int timed_sendto_recvfrom(int sockfd, unsigned char *request, size_t req_size, struct sockaddr_in *server_addr, double *elapsed_ms) {
    
    struct timeval start, end;
    unsigned char response[BUFFER_SIZE];
    socklen_t addr_len = sizeof(*server_addr);
    
    // Record start time
    gettimeofday(&start, NULL);
    
    // Send the request
    ssize_t sent = sendto(sockfd, request, req_size, 0, (struct sockaddr *)server_addr, sizeof(*server_addr));
    
    if (sent < 0) {
        perror("sendto failed");
        return -1;
    }
    
    // printf("Sent %zd bytes\n", sent);
    
    // Receive the response
    ssize_t received = recvfrom(sockfd, response, BUFFER_SIZE, 0, (struct sockaddr *)server_addr, &addr_len);
    
    // Record end time
    gettimeofday(&end, NULL);
    
    if (received < 0) {
        perror("recvfrom failed");
        return -1;
    }
    
    // printf("Received %zd bytes\n", received);
    
    // Calculate elapsed time
    *elapsed_ms = time_diff_ms(&start, &end);
    
    return received;
}
void averageTimedRequest(Packet *DNSQuery, int numRounds) {

    double elapsed_ms;
    int countSuccess = 0;
    int i, result;
    double totalTime = 0;
    double averageTime = 0;



    printf("=== Timing %d Requests ===\n", numRounds);
    
    for(i = 0; i < numRounds; i++) {
        result = timed_sendto_recvfrom(socket_fd, DNSQuery->message, DNSQuery->size, &server, &elapsed_ms);
        
        if (result > 0) {
            printf("Request %d: %.3f ms\n", i + 1, elapsed_ms);
            totalTime += elapsed_ms;
            countSuccess++;
        }

        usleep(100000);  // Sleep 100ms between requests
    }

    averageTime = totalTime/countSuccess;
    if (countSuccess > 0) {
        printf("-------------------------\n");
        printf("Average time: %.3f ms\n\n", averageTime);
    }
}

/*      Init Functions      */
void initDNSHeader(DNS_HEADER *header, unsigned short id) {

    header->id = htons(id);           // Convert to network byte order
    header->flags = htons(0x0100);    // Standard query with recursion desired
    header->qd_count = htons(1);      // 1 question
    header->an_count = 0;
    header->ns_count = 0;
    header->ar_count = 0;
}
void initDNSQuestion(DNS_QUESTION *question, const char *domain) {

    // Initialize QNAME
    size_t len = strlen(domain) + 2;  // +2 for length encoding; this probably needs to be updated depneding on how many dots are in domain name
    question->qname = malloc(len);
    
    // Convert domain to DNS format (e.g., "google.com" -> "\6google\3com\0")
    unsigned char *tmp = question->qname;
    const char *start = domain;
    const char *end;
    
    while ((end = strchr(start, '.')) != NULL) {
        size_t label_len = end - start;
        *tmp++ = (unsigned char)label_len;
        memcpy(tmp, start, label_len);
        tmp += label_len;
        start = end + 1;
    }
    
    // Last label
    size_t label_len = strlen(start);
    *tmp++ = (unsigned char)label_len;
    memcpy(tmp, start, label_len);
    tmp += label_len;
    *tmp = 0;  // Null terminator
    
    // Set qtype to A record (type 1) - network byte order
    unsigned char type[QTYPE_SIZE] = {0x00, 0x01};
    setQType(question, type);
    
    // Set qclass to IN (class 1) - network byte order
    unsigned char class[QCLASS_SIZE] = {0x00, 0x01};
    setQClass(question, class);
}
void initDNSPacket(Packet *DNSMessage, DNS_HEADER *header, DNS_QUESTION *question) {

    size_t message_len;
    size_t qname_len;
    unsigned char *tmp;

    // Get QNAME Length
    qname_len = 0;
    while (question->qname[qname_len] != 0) {
        qname_len++;
    }
    qname_len++; // +1 for null terminator

    message_len = sizeof(DNS_HEADER) + qname_len + QTYPE_SIZE + QCLASS_SIZE;
    DNSMessage->size = message_len;
    DNSMessage->message = malloc(message_len);

    tmp = DNSMessage->message;

    memcpy(tmp, &header->id, sizeof(header->id));
    tmp += sizeof(header->id);
    
    memcpy(tmp, &header->flags, sizeof(header->flags));
    tmp += sizeof(header->flags);
    
    memcpy(tmp, &header->qd_count, sizeof(header->qd_count));
    tmp += sizeof(header->qd_count);
    
    memcpy(tmp, &header->an_count, sizeof(header->an_count));
    tmp += sizeof(header->an_count);
    
    memcpy(tmp, &header->ns_count, sizeof(header->ns_count));
    tmp += sizeof(header->ns_count);
    
    memcpy(tmp, &header->ar_count, sizeof(header->ar_count));
    tmp += sizeof(header->ar_count);

    memcpy(tmp, question->qname, qname_len);
    tmp += qname_len;
    
    memcpy(tmp, question->qtype, QTYPE_SIZE);
    tmp += QTYPE_SIZE;
    
    memcpy(tmp, question->qclass, QCLASS_SIZE);
}


/*      Display Functions   */
void printDNSHeader(DNS_HEADER *header) {
   
    printf("DNS Header:\n");
    printf("  ID: %u\n", ntohs(header->id));
    printf("  Flags: 0x%04x\n", ntohs(header->flags));
    printf("  Questions: %u\n", ntohs(header->qd_count));
    printf("  Answers: %u\n", ntohs(header->an_count));
    printf("  Authority RRs: %u\n", ntohs(header->ns_count));
    printf("  Additional RRs: %u\n", ntohs(header->ar_count));
}
void printDNSQuestion(DNS_QUESTION *question) {
    
    unsigned char *tmp;
    unsigned short type;

    printf("\nDNS Question:\n");
    printf("  QNAME (hex): ");
    tmp = question->qname;
    while (*tmp != 0) {
        printf("%02x ", *tmp);
        tmp++;
    }
    printf("00\n");
    
    printf("  QTYPE: %02x%02x (", question->qtype[0], question->qtype[1]);
    type = (question->qtype[0] << 8) | question->qtype[1];
    if(type == 1) {
        printf("A");
    } else {
        printf("Unknown");
    }
    printf(")\n");
    
    printf("  QCLASS: %02x%02x (IN)\n", question->qclass[0], question->qclass[1]);
}
void printDNSPacketHex(Packet *packet) {

    size_t size = packet->size;
    size_t i;

    printf("Packet (%zu bytes):\n", size);
    for (i = 0; i < size; i++) {
        printf("%02x ", packet->message[i]);
        if ((i + 1) % 16 == 0) printf("\n");
    }
    if (size % 16 != 0) printf("\n");
}


void createConnection(char *server_ip, unsigned short protocol, unsigned short port) {

    if(protocol == 0) {
        socket_fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    }

    if(socket_fd > 0) {
        memset(&server, '\0', sizeof(server));
        server.sin_family = AF_INET;
        server.sin_addr.s_addr = inet_addr(server_ip);
        server.sin_port = htons(port);
    } else {
        perror("Failed to Create Socket");
        exit(1);
    }
}
void closeConnection() {
    if(close(socket_fd) != 0) {
        perror("Failed to Close Socket");
        exit(1);
    }
}
/*
Message createDNSRequest() {
    Message DNSMessage = {
        .size = 0,
        .message = NULL
    };

    int i, message_len, rtn, offset, len, qname_size;
    DNS_HEADER *dns = NULL;
    qname_size = strlen(host) + 1;
    message_len = sizeof(DNS_HEADER) + qname_size + 5;
    unsigned char message[message_len];
    unsigned short flags = 0, qd_count = 0, an_count = 0, ns_count = 0, ar_count = 0, qtype = 0, qclass = 0;

    // clear buffers
    memset(message, 0, sizeof(message));

    // put the DNS Header info into the buffer
    dns = (DNS_HEADER*)&message;
    dns->id = (unsigned short)getpid();             // set id
    flags = flags ^ 0x0000;                         // set query                0... .... .... ....
    flags = flags ^ 0x0000;                         // set opcode               .000 0... .... ....
    flags = flags ^ 0x0000;                         // set authoritative answer .... .0.. .... ....
    flags = flags ^ 0x0000;                         // set truncated message    .... ..0. .... ....
    flags = flags ^ 0x0100;                         // set recursion desired    .... ...1 .... ....
    flags = flags ^ 0x0000;                         // set recursion available  .... .... 0... ....
    flags = flags ^ 0x0000;                         // set z (reserved)         .... .... .000 ....
    flags = flags ^ 0x0000;                         // set rcode                .... .... .... 0000
    dns->flags = htons(flags);
    dns->qd_count = htons(qd_count ^ 0x0001);       // set query count
    dns->an_count = an_count ^ 0x0000;              // set number of answer
    dns->ns_count = ns_count ^ 0x0000;              // set number of authoritative RR
    dns->ar_count = ar_count ^ 0x0000;              // set number of additional RR

    // put the QNAME, QTYPE, and QCLASS info into the buffer
    offset = sizeof(DNS_HEADER);
    char hostname[100];
    strncpy(hostname, host, strlen(host));
    char *tmp = hostname, *token;
    while ((token = strsep(&tmp, ".")) != NULL) {
        len = strlen(token);
        printf("length %d\n", len);
        message[offset++] = (unsigned char)(strlen(token));
        for(i = 0; i < len; i++) {
            message[offset++] = token[i];
        }
    }
    message[offset++] = (unsigned char)0;
    message[offset++] = (unsigned char)0;
    message[offset++] = (unsigned char)1;
    message[offset++] = (unsigned char)0;
    message[offset] = (unsigned char)1;


    // memcpy(packet.message, message, sizeof(message));
    DNSMessage.message = (unsigned char*)&message;
    DNSMessage.size = message_len;
    // packet.message = malloc(sizeof(message));
    // memcpy(packet.message, message, sizeof(message));
    return DNSMessage;
}
*/

Packet createDNSRequest() {
    
    DNS_HEADER header;
    DNS_QUESTION question;
    Packet DNSMessage;

    // Create DNS Header
    srand(time(NULL));
    initDNSHeader(&header, rand());
    // printDNSHeader(&header);

    // Create DNS Question
    initDNSQuestion(&question, host);
    // printDNSQuestion(&question);

    // Create DNS Packet
    initDNSPacket(&DNSMessage, &header, &question);
    // printDNSPacketHex(&DNSMessage);

    // Clean up
    //  freeDNSQuestion(&question);

    return DNSMessage;
}

struct timeval sendData() {

    int i, message_len, rtn, offset, len, qname_size;
    DNS_HEADER *dns = NULL;
    char rcv_buf[BUFFER_SIZE];
    qname_size = strlen(host) + 1;
    message_len = sizeof(DNS_HEADER) + qname_size + 5;
    unsigned char message[message_len];
    unsigned short flags = 0, qd_count = 0, an_count = 0, ns_count = 0, ar_count = 0, qtype = 0, qclass = 0;
    struct timeval t1, t2, result;

    // put the DNS Header info into the buffer
    dns = (DNS_HEADER*)&message;
    dns->id = (unsigned short)getpid();             // set id
    flags = flags ^ 0x0000;                         // set query                0... .... .... ....
    flags = flags ^ 0x0000;                         // set opcode               .000 0... .... ....
    flags = flags ^ 0x0000;                         // set authoritative answer .... .0.. .... ....
    flags = flags ^ 0x0000;                         // set truncated message    .... ..0. .... ....
    flags = flags ^ 0x0100;                         // set recursion desired    .... ...1 .... ....
    flags = flags ^ 0x0000;                         // set recursion available  .... .... 0... ....
    flags = flags ^ 0x0000;                         // set z (reserved)         .... .... .000 ....
    flags = flags ^ 0x0000;                         // set rcode                .... .... .... 0000
    dns->flags = htons(flags);
    dns->qd_count = htons(qd_count ^ 0x0001);       // set query count
    dns->an_count = an_count ^ 0x0000;              // set number of answer
    dns->ns_count = ns_count ^ 0x0000;              // set number of authoritative RR
    dns->ar_count = ar_count ^ 0x0000;              // set number of additional RR


    // put the QNAME, QTYPE, and QCLASS info into the buffer
    offset = sizeof(DNS_HEADER);
    char hostname[100];
    strncpy(hostname, host, strlen(host));
    char *tmp = hostname, *token;
    while ((token = strsep(&tmp, ".")) != NULL) {
        len = strlen(token);
        message[offset++] = (unsigned char)(strlen(token));
        for(i = 0; i < len; i++) {
            message[offset++] = token[i];
        }
    }
    message[offset++] = (unsigned char)0;
    message[offset++] = (unsigned char)0;
    message[offset++] = (unsigned char)1;
    message[offset++] = (unsigned char)0;
    message[offset] = (unsigned char)1;

    gettimeofday(&t1, NULL);
    if((rtn = sendto(socket_fd, (char *)message, message_len, 0, (struct sockaddr*)&server, sizeof(server))) < 0) {
        printf("return value: %d\n", rtn);
        perror("send failed");
    }

    if((rtn = recvfrom(socket_fd, rcv_buf, BUFFER_SIZE, 0, (struct sockaddr*)&server, (socklen_t*)&i)) > 0) {
        gettimeofday(&t2, NULL);
    } else {
        printf("rtn value: %d\n", rtn);
        perror("recieve failed");
    }

    result.tv_sec = t2.tv_sec - t1.tv_sec;
    result.tv_usec = t2.tv_usec - t1.tv_usec;
    return result;
}
void readDNSList(char *filename) {

    FILE *fp;
    int i, count, rtn;
    char rcv_buf[BUFFER_SIZE];
    char str[MAX_LINE_LENGTH];
    char *token;
    char buf_ip[MAX_IP_LENGTH], buf_prvd[MAX_PROVIDER_NAME];
    char *server_ip = buf_ip, *provider_name = buf_prvd;
    double elapsed_ms;


    // unsigned char message;[message_len];
    Packet message;

    fp = fopen(filename, "r");
    if (fp == NULL) {
        perror("File Open Error");
        exit(1);
    }

    while (fgets(str, MAX_LINE_LENGTH, fp) != NULL) {
        // format should be "[ip_address],[provider name]"
        // getIP(str, buf_ip, MAX_IP_LENGTH);
        // getProviderName(str, buf_prvd, MAX_PROVIDER_NAME);

        const char *delimiter = ",";
        char *token2;
    
        // Get the first token
        token2 = strtok(str, delimiter);
        copyToBuffer(token2, buf_ip);

        token2 = strtok(NULL, delimiter);
        if(token2 != NULL) {
            copyToBuffer(token2, buf_prvd);
        }
        
        // if (token2 = strtok(str, delimiter)) {
        //     server_ip
        // }
        // // Walk through other tokens
        // while (token != NULL) {
        //     // Subsequent calls to strtok with NULL continue from the last position
        //     token = strtok(NULL, delimiter);
        //     if (token != NULL) {
        //         printf("Token: %s\n", token);
        //     }
        // }



        printf("Provider: %-15s\tIP: %s\n", provider_name, server_ip);

        createConnection(server_ip, 0, DNS_PORT);
        message = createDNSRequest();
        averageTimedRequest(&message, MAX_ATTEMPTS);

        // printf("=== Timing round-trip (send + receive) ===\n");
        // int result = timed_sendto_recvfrom(socket_fd, message.message, message.size, &server, &elapsed_ms);
        // if (result > 0) {
        //     printf("Round-trip time: %.3f ms\n", elapsed_ms);
        // }
        
        freeDNSPacketMessage(&message);
        closeConnection();
    }

    fclose(fp);
}
void printUsage(const char *prog_name) {
    printf("Usage: %s [OPTIONS]\n", prog_name);
    printf("Options:\n");
    printf("  -h, --help            Show this help message\n");
    printf("  -v, --verbose         Enable verbose output\n");
    printf("  -o, --output FILE     Output file path\n");
    printf("  -r, --resolvers FILE  Input file path\n");
}
Options parseCLI(int argc, char *argv[]) {
    Options opts = {
        .verbose = false,
        .help = false,
        .output = NULL,
        .resolver_list = NULL
    };

    // Define long options
    static struct option long_options[] = {
        {"help",        no_argument,       0, 'h'},
        {"verbose",     no_argument,       0, 'v'},
        {"output",      required_argument, 0, 'o'},
        {"resolvers",   required_argument, 0, 'r'},
        {0,             0,                 0,  0 }
    };

    int opt;
    int option_index = 0;

    // Parse command line arguments
    while ((opt = getopt_long(argc, argv, "hvo:r:", long_options, &option_index)) != -1) {
        switch (opt) {
            case 'h':
                opts.help = true;
                break;
            case 'v':
                opts.verbose = true;
                break;
            case 'o':
                opts.output = optarg;
                break;
            case 'r':
                opts.resolver_list = optarg;
                break;
            case '?':
                // getopt_long already printed an error message
                exit(1);
            default:
                fprintf(stderr, "Error: Unknown option\n");
                printUsage(argv[0]);
                exit(1);
        }
    }

    // Handle any remaining non-option arguments
    if (optind < argc) {
        printf("Non-option arguments: ");
        while (optind < argc) {
            printf("%s ", argv[optind++]);
        }
        printf("\n");
    }

    return opts;
}

int main(int argc, char **argv) {
    
    //Read in the CLI options from user
    Options opts = parseCLI(argc, argv);

    //Display help usage and quit
    if(opts.help) {
        printUsage(argv[0]);
        return 0;
    }
    
    if(opts.resolver_list == NULL) {
        printf("No DNS resolver list provided\n");
        return 1;
    }
    
    readDNSList(opts.resolver_list);

    //////////////////////////////////////
    //  Show the parsed options
    //////////////////////////////////////
    char *filename = opts.resolver_list;
    char fullpath[PATH_MAX];
    if (realpath(filename, fullpath) == NULL) {
        perror("realpath");
        fprintf(stderr, "Could not resolve path for: %s\n", filename);
        return 1;
    }
    printf("\n\n\nDEBUGGING OUTPUT:\n");
    printf("Parsed options:\n");
    printf("  Verbose: %s\n", opts.verbose ? "yes" : "no");
    printf("  Output: %s\n", opts.output ? opts.output : "(none)");
    printf("  Resolvers List: %s\n", opts.resolver_list ? fullpath : "(none)");

    return 0;
}
