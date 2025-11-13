#include <semaphore.h>
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <time.h>
#include <sys/wait.h>

void dear_old_dad(int *BankAccount, sem_t *mutex);
void lovable_mom(int *BankAccount, sem_t *mutex);
void poor_student(int *BankAccount, sem_t *mutex, int student_num);

int main(int argc, char **argv)
{
    int fd, zero = 0;
    int *BankAccount;
    sem_t *mutex;
    int num_parents = 1;  // Default: 1 parent (Dad only)
    int num_children = 1; // Default: 1 child
    
    // Parse command line arguments
    if (argc == 3) {
        num_parents = atoi(argv[1]);
        num_children = atoi(argv[2]);
        
        if (num_parents < 1 || num_parents > 2) {
            printf("Number of parents must be 1 (Dad only) or 2 (Dad and Mom)\n");
            exit(1);
        }
        
        if (num_children < 1) {
            printf("Number of children must be at least 1\n");
            exit(1);
        }
    } else if (argc != 1) {
        printf("Usage: %s [num_parents num_children]\n", argv[0]);
        printf("  num_parents: 1 (Dad only) or 2 (Dad and Mom)\n");
        printf("  num_children: number of Poor Student processes\n");
        printf("Example: %s 2 10\n", argv[0]);
        exit(1);
    }
    
    printf("Starting with %d parent(s) and %d child(ren)\n", num_parents, num_children);
    
    // Seed random number generator
    srand(time(NULL));
    
    // Create shared memory for BankAccount
    fd = open("account.txt", O_RDWR | O_CREAT, S_IRWXU);
    write(fd, &zero, sizeof(int));
    BankAccount = mmap(NULL, sizeof(int), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    
    // Initialize BankAccount to 0
    *BankAccount = 0;
    
    // Create semaphore for mutual exclusion
    sem_unlink("banksemaphore"); // Clean up any existing semaphore
    if ((mutex = sem_open("banksemaphore", O_CREAT, 0644, 1)) == SEM_FAILED) {
        perror("semaphore initialization");
        exit(1);
    }
    
    // Create child processes (Poor Students)
    int i;
    for (i = 0; i < num_children; i++) {
        pid_t pid = fork();
        
        if (pid < 0) {
            perror("fork failed for child");
            exit(1);
        }
        else if (pid == 0) {
            // Child Process - Poor Student
            srand(time(NULL) + getpid()); // Unique seed for each child
            poor_student(BankAccount, mutex, i + 1);
            exit(0);
        }
    }
    
    // Create Mom process if num_parents == 2
    if (num_parents == 2) {
        pid_t pid = fork();
        
        if (pid < 0) {
            perror("fork failed for mom");
            exit(1);
        }
        else if (pid == 0) {
            // Lovable Mom Process
            srand(time(NULL) + getpid()); // Unique seed
            lovable_mom(BankAccount, mutex);
            exit(0);
        }
    }
    
    // Parent Process - Dear Old Dad
    dear_old_dad(BankAccount, mutex);
    
    return 0;
}

void dear_old_dad(int *BankAccount, sem_t *mutex)
{
    while(1) {
        sleep(rand() % 6); // Sleep 0-5 seconds
        
        printf("Dear Old Dad: Attempting to Check Balance\n");
        
        int randNum = rand();
        
        if (randNum % 2 == 0) {
            // Even - Check if deposit needed
            sem_wait(mutex);
            int localBalance = *BankAccount;
            sem_post(mutex);
            
            if (localBalance < 100) {
                // Deposit money
                sem_wait(mutex); // Enter critical section
                
                localBalance = *BankAccount;
                int depositRand = rand();
                
                if (depositRand % 2 == 0) {
                    int amount = rand() % 101; // 0-100
                    if (amount == 0) amount = 1; // Ensure non-zero deposit
                    
                    localBalance += amount;
                    printf("Dear old Dad: Deposits $%d / Balance = $%d\n", amount, localBalance);
                    
                    *BankAccount = localBalance;
                } else {
                    printf("Dear old Dad: Doesn't have any money to give\n");
                }
                
                sem_post(mutex); // Leave critical section
            } else {
                printf("Dear old Dad: Thinks Student has enough Cash ($%d)\n", localBalance);
            }
        } else {
            // Odd - Just check balance
            sem_wait(mutex);
            int localBalance = *BankAccount;
            sem_post(mutex);
            
            printf("Dear Old Dad: Last Checking Balance = $%d\n", localBalance);
        }
    }
}

void lovable_mom(int *BankAccount, sem_t *mutex)
{
    while(1) {
        sleep(rand() % 11); // Sleep 0-10 seconds
        
        printf("Loveable Mom: Attempting to Check Balance\n");
        
        // Check balance
        sem_wait(mutex);
        int localBalance = *BankAccount;
        sem_post(mutex);
        
        if (localBalance <= 100) {
            // Always deposit if balance <= 100
            sem_wait(mutex); // Enter critical section
            
            localBalance = *BankAccount;
            int amount = rand() % 126; // 0-125
            if (amount == 0) amount = 1; // Ensure non-zero deposit
            
            localBalance += amount;
            printf("Lovable Mom: Deposits $%d / Balance = $%d\n", amount, localBalance);
            
            *BankAccount = localBalance;
            
            sem_post(mutex); // Leave critical section
        }
    }
}

void poor_student(int *BankAccount, sem_t *mutex, int student_num)
{
    while(1) {
        sleep(rand() % 6); // Sleep 0-5 seconds
        
        if (student_num > 1) {
            printf("Poor Student %d: Attempting to Check Balance\n", student_num);
        } else {
            printf("Poor Student: Attempting to Check Balance\n");
        }
        
        int randNum = rand();
        
        if (randNum % 2 == 0) {
            // Even - Attempt to withdraw
            sem_wait(mutex); // Enter critical section
            
            int localBalance = *BankAccount;
            int need = rand() % 51; // 0-50
            
            if (student_num > 1) {
                printf("Poor Student %d needs $%d\n", student_num, need);
            } else {
                printf("Poor Student needs $%d\n", need);
            }
            
            if (need <= localBalance) {
                localBalance -= need;
                if (student_num > 1) {
                    printf("Poor Student %d: Withdraws $%d / Balance = $%d\n", student_num, need, localBalance);
                } else {
                    printf("Poor Student: Withdraws $%d / Balance = $%d\n", need, localBalance);
                }
            } else {
                if (student_num > 1) {
                    printf("Poor Student %d: Not Enough Cash ($%d)\n", student_num, localBalance);
                } else {
                    printf("Poor Student: Not Enough Cash ($%d)\n", localBalance);
                }
            }
            
            *BankAccount = localBalance;
            
            sem_post(mutex); // Leave critical section
        } else {
            // Odd - Just check balance
            sem_wait(mutex);
            int localBalance = *BankAccount;
            sem_post(mutex);
            
            if (student_num > 1) {
                printf("Poor Student %d: Last Checking Balance = $%d\n", student_num, localBalance);
            } else {
                printf("Poor Student: Last Checking Balance = $%d\n", localBalance);
            }
        }
    }
}