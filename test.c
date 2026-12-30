#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#include <time.h>
#include <sys/time.h>
#include <errno.h>

#define DNS_PORT 53
#define BUFFER_SIZE 512

// Calculate time difference in milliseconds
double time_diff_ms(struct timeval *start, struct timeval *end) {

    double diff = (end->tv_sec - start->tv_sec) * 1000.0 + (end->tv_usec - start->tv_usec) / 1000.0;
    return diff;
}

// Calculate time difference in microseconds
long time_diff_us(struct timeval *start, struct timeval *end) {

    long diff = (end->tv_sec - start->tv_sec) * 1000000L + (end->tv_usec - start->tv_usec);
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
    
    printf("Sent %zd bytes\n", sent);
    
    // Receive the response
    ssize_t received = recvfrom(sockfd, response, BUFFER_SIZE, 0, (struct sockaddr *)server_addr, &addr_len);
    
    // Record end time
    gettimeofday(&end, NULL);
    
    if (received < 0) {
        perror("recvfrom failed");
        return -1;
    }
    
    printf("Received %zd bytes\n", received);
    
    // Calculate elapsed time
    *elapsed_ms = time_diff_ms(&start, &end);
    
    return received;
}

// Set socket timeout
int set_socket_timeout(int sockfd, int seconds) {
    struct timeval timeout;
    timeout.tv_sec = seconds;
    timeout.tv_usec = 0;
    
    if (setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
        perror("setsockopt SO_RCVTIMEO failed");
        return -1;
    }
    
    return 0;
}

int main() {
    int sockfd;
    struct sockaddr_in server_addr;
    double elapsed_ms;
    
    // Create UDP socket
    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        perror("socket creation failed");
        return 1;
    }
    
    // Set socket timeout (5 seconds)
    set_socket_timeout(sockfd, 5);
    
    // Configure DNS server address (Google DNS: 8.8.8.8)
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(DNS_PORT);
    
    if (inet_pton(AF_INET, "8.8.8.8", &server_addr.sin_addr) <= 0) {
        perror("Invalid address");
        close(sockfd);
        return 1;
    }
    
    // Simple DNS query packet (asking for google.com A record)
    // This is a minimal example - in practice you'd build this properly
    unsigned char dns_query[] = {
        0x30, 0x39,  // Transaction ID
        0x01, 0x00,  // Flags: standard query
        0x00, 0x01,  // Questions: 1
        0x00, 0x00,  // Answer RRs: 0
        0x00, 0x00,  // Authority RRs: 0
        0x00, 0x00,  // Additional RRs: 0
        // Question: google.com
        0x06, 0x67, 0x6f, 0x6f, 0x67, 0x6c, 0x65,  // "google"
        0x03, 0x63, 0x6f, 0x6d,                     // "com"
        0x00,        // Null terminator
        0x00, 0x01,  // Type: A
        0x00, 0x01   // Class: IN
    };
    
    printf("=== Timing round-trip (send + receive) ===\n");
    int result = timed_sendto_recvfrom(sockfd, dns_query, sizeof(dns_query),
                                       &server_addr, &elapsed_ms);
    
    if (result > 0) {
        printf("Round-trip time: %.3f ms\n", elapsed_ms);
    }





    
    
    // Example: Multiple requests to calculate average
    printf("\n=== Running 5 timed requests ===\n");
    double total_time = 0;
    int success_count = 0;
    
    for (int i = 0; i < 5; i++) {
        result = timed_sendto_recvfrom(sockfd, dns_query, sizeof(dns_query),
                                       &server_addr, &elapsed_ms);
        
        if (result > 0) {
            printf("Request %d: %.3f ms\n", i + 1, elapsed_ms);
            total_time += elapsed_ms;
            success_count++;
        }
        
        usleep(100000);  // Sleep 100ms between requests
    }
    
    if (success_count > 0) {
        printf("\nAverage time: %.3f ms\n", total_time / success_count);
    }
    
    close(sockfd);
    return 0;
}