#include <stdlib.h>
#include <string.h>
#include <rabbitmq-c/tcp_socket.h>

#include "common.h"

#include <stdio.h>

static amqp_bytes_t queue(int id, char* name) {
    if (id == CONTROLLER) {
        return amqp_cstring_bytes("controller");
    }
    sprintf(name, "node.%d", id);
    return amqp_cstring_bytes(name);
}

amqp_connection_state_t broker_connect(void) {
    amqp_connection_state_t broker = amqp_new_connection();
    amqp_socket_open(amqp_tcp_socket_new(broker), "localhost", 5672);
    amqp_login(broker, "/", 0, AMQP_DEFAULT_FRAME_SIZE, 0, AMQP_SASL_METHOD_PLAIN, "guest", "guest");
    amqp_channel_open(broker, 1);
    return broker;
}

void broker_listen(amqp_connection_state_t broker, int id) {
    char name[16];
    amqp_queue_declare(broker, 1, queue(id, name), 0, 0, 1, 1, amqp_empty_table);
    amqp_basic_consume(broker, 1, queue(id, name), amqp_empty_bytes, 0, 1, 0, amqp_empty_table);
}

void broker_send(amqp_connection_state_t broker, int to, const char* message) {
    char name[16];
    amqp_basic_publish(broker, 1, amqp_empty_bytes, queue(to, name), 0, 0, NULL, amqp_cstring_bytes(message));
}

char* broker_receive(amqp_connection_state_t broker) {
    amqp_envelope_t envelope;
    amqp_maybe_release_buffers(broker);
    if (amqp_consume_message(broker, &envelope, NULL, 0).reply_type != AMQP_RESPONSE_NORMAL) {
        return NULL;
    }
    size_t length = envelope.message.body.len;
    char* message = malloc(length + 1);
    memcpy(message, envelope.message.body.bytes, length);
    message[length] = '\0';
    amqp_destroy_envelope(&envelope);
    return message;
}

void start_worker(int id) {
    char command[32];
    snprintf(command, sizeof(command), "worker.exe %d", id);
    STARTUPINFOA startup = {.cb = sizeof(startup)};
    PROCESS_INFORMATION process;
    if (CreateProcessA(NULL, command, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &startup, &process)) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
}
