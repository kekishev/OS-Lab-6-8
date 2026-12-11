#include <stdlib.h>
#include <string.h>

#include "common/common.h"

static long long sum_numbers(char* numbers) {
    long long sum = 0;
    for (char* k = strtok(numbers, " "); k; k = strtok(NULL, " ")) {
        sum += atoi(k);
    }
    return sum;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        return 1;
    }
    int me = atoi(argv[1]);
    amqp_connection_state_t broker = broker_connect();
    broker_listen(broker, me);

    char reply[64];
    snprintf(reply, sizeof(reply), "created %d %lu", me, GetCurrentProcessId());
    broker_send(broker, CONTROLLER, reply);

    char* message;
    while ((message = broker_receive(broker))) {
        if (strncmp(message, "create", 6) == 0) {
            start_worker(atoi(message + 6));
        } else if (strncmp(message, "exec", 4) == 0) {
            snprintf(reply, sizeof(reply), "sum %d %lld", me, sum_numbers(message + 4));
            broker_send(broker, CONTROLLER, reply);
        } else if (strcmp(message, "ping") == 0) {
            snprintf(reply, sizeof(reply), "pong %d", me);
            broker_send(broker, CONTROLLER, reply);
        }
        free(message);
    }
    return 0;
}
