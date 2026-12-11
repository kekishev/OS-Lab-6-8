#ifndef COMMON_H
#define COMMON_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <rabbitmq-c/amqp.h>

#define NODE_LIMIT 128
#define CONTROLLER (-1)

amqp_connection_state_t broker_connect(void);
void broker_listen(amqp_connection_state_t broker, int id);
void broker_send(amqp_connection_state_t broker, int to, const char* message);
char* broker_receive(amqp_connection_state_t broker);
void start_worker(int id);

#endif
