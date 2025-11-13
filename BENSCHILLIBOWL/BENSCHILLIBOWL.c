#include "BENSCHILLIBOWL.h"

#include <assert.h>
#include <stdlib.h>
#include <time.h>
#include <pthread.h>

bool IsEmpty(BENSCHILLIBOWL* bcb);
bool IsFull(BENSCHILLIBOWL* bcb);
void AddOrderToBack(Order **orders, Order *order);

// Global menu definition
MenuItem BENSCHILLIBOWLMenu[] = { 
    "BensChilli", 
    "BensHalfSmoke", 
    "BensHotDog", 
    "BensChilliCheeseFries", 
    "BensShake",
    "BensSoda"
};

int NUM_MENU_ITEMS = sizeof(BENSCHILLIBOWLMenu) / sizeof(MenuItem);

// ---- Internal global state for the restaurant queue ----

// Queue head
static Order *order_queue_head = NULL;

// Bounded-buffer parameters and counters
static int g_max_size = 0;
static int g_current_size = 0;
static int g_expected_num_orders = 0;
static int g_orders_received = 0;
static int g_orders_fulfilled = 0;

// Synchronization objects
static pthread_mutex_t g_mutex;
static pthread_cond_t g_can_add_orders;
static pthread_cond_t g_can_get_orders;

// --------------------------------------------------------

/* Select a random item from the Menu and return it */
MenuItem PickRandomMenuItem() {
    int index = rand() % NUM_MENU_ITEMS;
    return BENSCHILLIBOWLMenu[index];
}

/* Allocate memory for the Restaurant, then create the mutex and
 * condition variables needed to instantiate the Restaurant
 */
BENSCHILLIBOWL* OpenRestaurant(int max_size, int expected_num_orders) {
    // Seed RNG once (safe enough for this lab)
    srand((unsigned int)time(NULL));

    BENSCHILLIBOWL *bcb = (BENSCHILLIBOWL*)malloc(sizeof(BENSCHILLIBOWL));
    if (bcb == NULL) {
        perror("malloc");
        return NULL;
    }

    // Initialize internal global state
    g_max_size = max_size;
    g_expected_num_orders = expected_num_orders;
    g_current_size = 0;
    g_orders_received = 0;
    g_orders_fulfilled = 0;
    order_queue_head = NULL;

    pthread_mutex_init(&g_mutex, NULL);
    pthread_cond_init(&g_can_add_orders, NULL);
    pthread_cond_init(&g_can_get_orders, NULL);

    printf("Restaurant is open! Max size = %d, expecting %d orders.\n",
           g_max_size, g_expected_num_orders);

    return bcb;
}

/* check that the number of orders received is equal to the number handled
 * (i.e., fulfilled). Remember to deallocate your resources
 */
void CloseRestaurant(BENSCHILLIBOWL* bcb) {
    pthread_mutex_lock(&g_mutex);

    printf("Closing restaurant...\n");
    printf("Orders received:  %d\n", g_orders_received);
    printf("Orders fulfilled: %d\n", g_orders_fulfilled);

    assert(g_orders_received == g_expected_num_orders);
    assert(g_orders_fulfilled == g_expected_num_orders);

    pthread_mutex_unlock(&g_mutex);

    pthread_mutex_destroy(&g_mutex);
    pthread_cond_destroy(&g_can_add_orders);
    pthread_cond_destroy(&g_can_get_orders);

    // Clean up any remaining orders in queue (should be none if asserts hold)
    while (order_queue_head != NULL) {
        Order *tmp = order_queue_head;
        order_queue_head = order_queue_head->next;
        free(tmp);
    }

    free(bcb);
}

/* add an order to the back of queue */
int AddOrder(BENSCHILLIBOWL* bcb, Order* order) {
    (void)bcb; // unused handle, state is in globals

    pthread_mutex_lock(&g_mutex);

    // If we've already received all expected orders, ignore
    if (g_orders_received >= g_expected_num_orders) {
        pthread_mutex_unlock(&g_mutex);
        return -1;
    }

    // Wait until there is space in the bounded buffer
    while (IsFull(bcb)) {
        pthread_cond_wait(&g_can_add_orders, &g_mutex);
    }

    // Add to queue
    AddOrderToBack(&order_queue_head, order);
    g_current_size++;
    g_orders_received++;

    // Wake up a waiting cook
    pthread_cond_signal(&g_can_get_orders);

    pthread_mutex_unlock(&g_mutex);
    return 0;
}

/* remove an order from the queue */
Order *GetOrder(BENSCHILLIBOWL* bcb) {
    (void)bcb; // unused handle

    pthread_mutex_lock(&g_mutex);

    // While there are still orders expected but the queue is empty, wait
    while (IsEmpty(bcb) && g_orders_fulfilled < g_expected_num_orders) {
        pthread_cond_wait(&g_can_get_orders, &g_mutex);
    }

    // If no orders left to fulfill and queue is empty, we're done
    if (IsEmpty(bcb) && g_orders_fulfilled >= g_expected_num_orders) {
        // Wake any other cooks also waiting so they can exit
        pthread_cond_broadcast(&g_can_get_orders);
        pthread_mutex_unlock(&g_mutex);
        return NULL;
    }

    // Remove from front of the queue
    Order *order = order_queue_head;
    if (order != NULL) {
        order_queue_head = order_queue_head->next;
        order->next = NULL;
        g_current_size--;
        g_orders_fulfilled++;

        // Space freed, allow customers to add more
        pthread_cond_signal(&g_can_add_orders);
    }

    pthread_mutex_unlock(&g_mutex);
    return order;
}

// Optional helper functions (you can implement if you think they would be useful)
bool IsEmpty(BENSCHILLIBOWL* bcb) {
    (void)bcb; // unused
    return (g_current_size == 0);
}

bool IsFull(BENSCHILLIBOWL* bcb) {
    (void)bcb; // unused
    return (g_current_size >= g_max_size);
}

/* this method adds order to rear of queue (linked list) */
void AddOrderToBack(Order **orders, Order *order) {
    order->next = NULL;

    if (*orders == NULL) {
        *orders = order;
        return;
    }

    Order *curr = *orders;
    while (curr->next != NULL) {
        curr = curr->next;
    }
    curr->next = order;
}