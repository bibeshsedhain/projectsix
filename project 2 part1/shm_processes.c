
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <signal.h>
#include <semaphore.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/wait.h>

typedef struct {
    int BankAccount;
    sem_t mutex;
} SharedData;

static volatile sig_atomic_t running = 1;

static void stop_program(int signal_number) {
    (void)signal_number;
    running = 0;
}

static int lock_account(SharedData *shared) {
    while (sem_wait(&shared->mutex) == -1) {
        if (errno == EINTR) {
            if (!running) return 0;
            continue;
        }
        perror("sem_wait");
        return 0;
    }
    return 1;
}

static void unlock_account(SharedData *shared) {
    if (sem_post(&shared->mutex) == -1) {
        perror("sem_post");
    }
}

static void random_sleep(int maximum) {
    unsigned int seconds = (unsigned int)(rand() % (maximum + 1));

    while (seconds > 0 && running) {
        seconds = sleep(seconds);
    }
}

// Dear Old Dad - Parent Process
static void DearOldDad(SharedData *shared) {
    int localBalance = 0;

    while (running) {
        random_sleep(5);
        if (!running) break;

        printf("Dear Old Dad: Attempting to Check Balance\n");

        if (rand() % 2 == 0) {
            if (localBalance < 100) {
                if (!lock_account(shared)) break;

                localBalance = shared->BankAccount;
                int amount = rand() % 101;

                if (rand() % 2 == 0) {
                    localBalance += amount;

                    printf("Dear old Dad: Deposits $%d / Balance = $%d\n",
                           amount, localBalance);
                } else {
                    printf("Dear old Dad: Doesn't have any money to give\n");
                }

                shared->BankAccount = localBalance;
                unlock_account(shared);
            } else {
                printf("Dear old Dad: Thinks Student has enough Cash ($%d)\n",
                       localBalance);
            }
        } else {
            printf("Dear Old Dad: Last Checking Balance = $%d\n",
                   localBalance);
        }
    }
}

// Poor Student - Child Process
static void PoorStudent(SharedData *shared, int studentNumber) {
    int localBalance = 0;

    while (running) {
        random_sleep(5);
        if (!running) break;

        printf("Poor Student #%d: Attempting to Check Balance\n",
               studentNumber);

        if (rand() % 2 == 0) {
            if (!lock_account(shared)) break;

            localBalance = shared->BankAccount;
            int need = rand() % 51;

            printf("Poor Student needs $%d\n", need);

            if (need <= localBalance) {
                localBalance -= need;

                printf("Poor Student #%d: Withdraws $%d / Balance = $%d\n",
                       studentNumber, need, localBalance);
            } else {
                printf("Poor Student #%d: Not Enough Cash ($%d)\n",
                       studentNumber, localBalance);
            }

            shared->BankAccount = localBalance;
            unlock_account(shared);
        } else {
            printf("Poor Student #%d: Last Checking Balance = $%d\n",
                   studentNumber, localBalance);
        }
    }
}

// Extra Credit - Lovable Mom
static void LovableMom(SharedData *shared) {
    int localBalance = 0;

    while (running) {
        random_sleep(10);
        if (!running) break;

        printf("Loveable Mom: Attempting to Check Balance\n");

        if (localBalance <= 100) {
            if (!lock_account(shared)) break;

            localBalance = shared->BankAccount;
            int amount = rand() % 126;

            localBalance += amount;

            printf("Lovable Mom: Deposits $%d / Balance = $%d\n",
                   amount, localBalance);

            shared->BankAccount = localBalance;
            unlock_account(shared);
        } else {
            printf("Loveable Mom: Thinks Student has enough Cash ($%d)\n",
                   localBalance);
        }
    }
}

int main(int argc, char *argv[]) {
    int parentCount = 1;
    int studentCount = 1;

    // Read command-line arguments
    if (argc != 1 && argc != 3) {
        fprintf(stderr,
                "Usage: %s [1|2] [number_of_students]\n", argv[0]);
        return 1;
    }

    if (argc == 3) {
        char *end;

        long parents = strtol(argv[1], &end, 10);

        if (*end != '\0' || (parents != 1 && parents != 2)) {
            fprintf(stderr, "Parent count must be 1 or 2.\n");
            return 1;
        }

        parentCount = (int)parents;

        long students = strtol(argv[2], &end, 10);

        if (*end != '\0' || students < 1 || students > 1000) {
            fprintf(stderr,
                    "Student count must be between 1 and 1000.\n");
            return 1;
        }

        studentCount = (int)students;
    }

    setvbuf(stdout, NULL, _IONBF, 0);

    // Handle termination signals
    struct sigaction action = {0};
    action.sa_handler = stop_program;

    sigemptyset(&action.sa_mask);
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);

    // Create shared memory
    int ShmID = shmget(
        IPC_PRIVATE,
        sizeof(SharedData),
        IPC_CREAT | 0600
    );

    if (ShmID == -1) {
        perror("shmget");
        return 1;
    }

    SharedData *shared = shmat(ShmID, NULL, 0);

    if (shared == (void *)-1) {
        perror("shmat");
        shmctl(ShmID, IPC_RMID, NULL);
        return 1;
    }

    // Initialize shared bank account
    shared->BankAccount = 0;

    // Initialize process-shared semaphore
    if (sem_init(&shared->mutex, 1, 1) == -1) {
        perror("sem_init");
        shmdt(shared);
        shmctl(ShmID, IPC_RMID, NULL);
        return 1;
    }

    // Shared memory is removed after all processes detach
    shmctl(ShmID, IPC_RMID, NULL);

    // Allocate storage for child process IDs
    pid_t *children = calloc(
        (size_t)studentCount + (parentCount == 2),
        sizeof(pid_t)
    );

    if (!children) {
        perror("calloc");
        sem_destroy(&shared->mutex);
        shmdt(shared);
        return 1;
    }

    int count = 0;

    // Create students and optional Mom process
    for (int i = 1;
         i <= studentCount + (parentCount == 2);
         i++) {

        pid_t pid = fork();

        if (pid == -1) {
            perror("fork");
            running = 0;
            break;
        }

        if (pid == 0) {
            srand((unsigned int)(time(NULL) ^ (getpid() << 8)));

            if (parentCount == 2 && i == studentCount + 1) {
                LovableMom(shared);
            } else {
                PoorStudent(shared, i);
            }

            shmdt(shared);
            _exit(0);
        }

        children[count++] = pid;
    }

    // Original parent process runs Dear Old Dad
    srand((unsigned int)(time(NULL) ^ getpid()));

    if (running) {
        DearOldDad(shared);
    }

    // Terminate child processes
    for (int i = 0; i < count; i++) {
        kill(children[i], SIGTERM);
    }

    // Wait for child processes to finish
    for (int i = 0; i < count; i++) {
        while (waitpid(children[i], NULL, 0) == -1 &&
               errno == EINTR) {
        }
    }

    // Clean up
    free(children);
    sem_destroy(&shared->mutex);
    shmdt(shared);

    return 0;
}
