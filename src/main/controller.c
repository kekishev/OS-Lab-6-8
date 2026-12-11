#include <stdlib.h>
#include <string.h>

#include "common/common.h"

#define MAX_NUMBERS 1000000
#define ANSWER_TIMEOUT 2000

typedef struct {
    int id;
    int parent;
    HANDLE process;
} Node;

static Node nodes[NODE_LIMIT];
static amqp_connection_state_t broker;

static int waiting_id;
static long long answer;
static HANDLE answered;

static int find_node(int id) {
    for (int i = 0; i < NODE_LIMIT; ++i) {
        if (nodes[i].process && nodes[i].id == id) {
            return i;
        }
    }
    return -1;
}

static int read_number(int* value) {
    int c = getchar();

    while (c == ' ' || c == '\t') {
        c = getchar();
    }

    ungetc(c, stdin);
    return c != '\n' && scanf("%d", value) == 1;
}

static int available(int i) {
    return WaitForSingleObject(nodes[i].process, 0) == WAIT_TIMEOUT;
}

static DWORD WINAPI read_answers(LPVOID answers) {
    char* message;
    while ((message = broker_receive(answers))) {
        char word[16];
        int id;
        long long value = 0;
        sscanf(message, "%15s %d %lld", word, &id, &value);
        if (strcmp(word, "sum") == 0) {
            printf("Ok:%d: %lld\n", id, value);
        } else if (id == waiting_id) {
            answer = value;
            SetEvent(answered);
        }
        free(message);
    }
    return 0;
}

static void expect_answer(int id) {
    waiting_id = id;
    ResetEvent(answered);
}

static int answer_arrived(void) {
    return WaitForSingleObject(answered, ANSWER_TIMEOUT) == WAIT_OBJECT_0;
}

static void create_node(int id, int parent_id) {
    int parent = find_node(parent_id);
    int slot = 0;
    while (slot < NODE_LIMIT && nodes[slot].process) {
        ++slot;
    }
    if (find_node(id) >= 0) {
        puts("Error: Already exists");
        return;
    }
    if (parent_id != CONTROLLER && parent < 0) {
        puts("Error: Parent not found");
        return;
    }
    if (slot == NODE_LIMIT) {
        puts("Error: Too many nodes");
        return;
    }
    if (parent >= 0 && !available(parent)) {
        puts("Error: Parent is unavailable");
        return;
    }

    expect_answer(id);
    if (parent < 0) {
        start_worker(id);
    } else {
        char message[32];
        snprintf(message, sizeof(message), "create %d", id);
        broker_send(broker, parent_id, message);
    }
    if (!answer_arrived()) {
        puts(parent < 0 ? "Error: Cannot create node" : "Error: Parent is unavailable");
        return;
    }
    nodes[slot] = (Node) {id, parent, OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, (DWORD) answer)};
    printf("Ok: %lld\n", answer);
}

static void exec_node(int id, int n) {
    char* message = malloc((size_t) n * 12 + 8);
    int length = sprintf(message, "exec");
    int count = 0;
    int k;
    while (count < n && read_number(&k)) {
        length += sprintf(message + length, " %d", k);
        ++count;
    }

    int i = find_node(id);
    if (count < n) {
        puts("Error: Invalid command");
        scanf("%*[^\n]");
    } else if (i < 0) {
        printf("Error:%d: Not found\n", id);
    } else if (!available(i)) {
        printf("Error:%d: Node is unavailable\n", id);
    } else {
        broker_send(broker, id, message);
    }
    free(message);
}

static void kill_branch(int i) {
    for (int child = 0; child < NODE_LIMIT; ++child) {
        if (nodes[child].process && nodes[child].parent == i) {
            kill_branch(child);
        }
    }
    TerminateProcess(nodes[i].process, 0);
    CloseHandle(nodes[i].process);
    nodes[i].process = NULL;
}

static void remove_node(int id) {
    int i = find_node(id);
    if (i < 0) {
        puts("Error: Not found");
        return;
    }
    int was_available = available(i);
    kill_branch(i);
    puts(was_available ? "Ok" : "Error: Node is unavailable");
}

static int ping(int i) {
    if (!available(i)) {
        return 0;
    }
    expect_answer(nodes[i].id);
    broker_send(broker, nodes[i].id, "ping");
    return answer_arrived();
}

static void ping_all(void) {
    char missing[NODE_LIMIT * 12 + 1] = "";
    for (int i = 0; i < NODE_LIMIT; ++i) {
        if (nodes[i].process && !ping(i)) {
            sprintf(missing + strlen(missing), "%s%d", missing[0] ? ";" : "", nodes[i].id);
        }
    }
    printf("Ok: %s\n", missing[0] ? missing : "-1");
}

static void kill_nodes_on_exit(void) {
    HANDLE job = CreateJobObjectA(NULL, NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {
        .BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
    };
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
    AssignProcessToJobObject(job, GetCurrentProcess());
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    kill_nodes_on_exit();
    broker = broker_connect();
    amqp_connection_state_t answers = broker_connect();
    broker_listen(answers, CONTROLLER);
    answered = CreateEventA(NULL, FALSE, FALSE, NULL);
    CreateThread(NULL, 0, read_answers, answers, 0, NULL);

    char command[16];
    int id, parent, n;
    while (scanf("%15s", command) == 1 && strcmp(command, "exit") != 0) {
        if (strcmp(command, "create") == 0 && read_number(&id) && read_number(&parent)) {
            create_node(id, parent);
        } else if (strcmp(command, "exec") == 0 && read_number(&id) && read_number(&n) && n > 0 && n <= MAX_NUMBERS) {
            exec_node(id, n);
        } else if (strcmp(command, "remove") == 0 && read_number(&id)) {
            remove_node(id);
        } else if (strcmp(command, "pingall") == 0) {
            ping_all();
        } else {
            puts("Error: Invalid command");
            scanf("%*[^\n]");
        }
    }
    return 0;
}
