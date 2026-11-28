
#include "BENSCHILLIBOWL.h"

#include <assert.h>
#include <stdlib.h>
#include <time.h>

bool IsEmpty(BENSCHILLIBOWL* bcb);
bool IsFull(BENSCHILLIBOWL* bcb);
void AddOrderToBack(Order **orders, Order *order);

MenuItem BENSCHILLIBOWLMenu[] = {
    "BensChilli",
    "BensHalfSmoke",
    "BensHotDog",
    "BensChilliCheeseFries",
    "BensShake",
    "BensHotCakes",
    "BensCake",
    "BensHamburger",
    "BensVeggieBurger",
    "BensOnionRings",
};

int BENSCHILLIBOWLMenuLength = 10;


// Pick a random item from the menu
MenuItem PickRandomMenuItem() {
    return BENSCHILLIBOWLMenu[
        rand() % BENSCHILLIBOWLMenuLength
    ];
}


// Open the restaurant
BENSCHILLIBOWL* OpenRestaurant(
    int max_size,
    int expected_num_orders
) {
    assert(max_size > 0);
    assert(expected_num_orders >= 0);

    BENSCHILLIBOWL *bcb = malloc(sizeof(*bcb));
    assert(bcb != NULL);

    bcb->orders = NULL;
    bcb->current_size = 0;
    bcb->max_size = max_size;
    bcb->next_order_number = 1;
    bcb->orders_handled = 0;
    bcb->expected_num_orders = expected_num_orders;

    // Initialize mutex
    assert(pthread_mutex_init(
        &bcb->mutex, NULL
    ) == 0);

    // Initialize condition variables
    assert(pthread_cond_init(
        &bcb->can_add_orders, NULL
    ) == 0);

    assert(pthread_cond_init(
        &bcb->can_get_orders, NULL
    ) == 0);

    printf("Restaurant is open!\n");

    return bcb;
}


// Close the restaurant
void CloseRestaurant(BENSCHILLIBOWL* bcb) {
    assert(bcb != NULL);

    pthread_mutex_lock(&bcb->mutex);

    // Verify all orders were fulfilled
    assert(
        bcb->orders_handled ==
        bcb->expected_num_orders
    );

    assert(bcb->current_size == 0);
    assert(IsEmpty(bcb));

    pthread_mutex_unlock(&bcb->mutex);

    // Destroy synchronization objects
    pthread_mutex_destroy(&bcb->mutex);
    pthread_cond_destroy(&bcb->can_add_orders);
    pthread_cond_destroy(&bcb->can_get_orders);

    // Free allocated memory
    free(bcb);

    printf("Restaurant is closed!\n");
}


// Add an order to the queue
int AddOrder(BENSCHILLIBOWL* bcb, Order* order) {
    assert(bcb != NULL);
    assert(order != NULL);

    pthread_mutex_lock(&bcb->mutex);

    // Wait if restaurant queue is full
    while (IsFull(bcb)) {
        pthread_cond_wait(
            &bcb->can_add_orders,
            &bcb->mutex
        );
    }

    // Assign order number
    order->order_number = bcb->next_order_number++;
    order->next = NULL;

    // Add to back of queue
    AddOrderToBack(&bcb->orders, order);

    bcb->current_size++;

    int order_number = order->order_number;

    // Notify waiting cooks
    pthread_cond_signal(&bcb->can_get_orders);

    pthread_mutex_unlock(&bcb->mutex);

    return order_number;
}


Order *GetOrder(BENSCHILLIBOWL* bcb) {
    assert(bcb != NULL);

    pthread_mutex_lock(&bcb->mutex);

    while (
        IsEmpty(bcb) &&
        bcb->orders_handled < bcb->expected_num_orders
    ) {
        pthread_cond_wait(
            &bcb->can_get_orders,
            &bcb->mutex
        );
    }

    if (IsEmpty(bcb)) {
        pthread_cond_broadcast(&bcb->can_get_orders);
        pthread_mutex_unlock(&bcb->mutex);

        printf("No more orders\n");
        return NULL;
    }

    Order *order = bcb->orders;

    bcb->orders = order->next;
    order->next = NULL;

    bcb->current_size--;

    // Track the order within the monitor
    bcb->orders_handled++;

    pthread_cond_signal(&bcb->can_add_orders);

    if (bcb->orders_handled == bcb->expected_num_orders) {
        pthread_cond_broadcast(&bcb->can_get_orders);
    }

    pthread_mutex_unlock(&bcb->mutex);

    return order;
}


// Check if queue is empty
bool IsEmpty(BENSCHILLIBOWL* bcb) {
    return bcb->current_size == 0;
}


// Check if queue is full
bool IsFull(BENSCHILLIBOWL* bcb) {
    return bcb->current_size >= bcb->max_size;
}


// Add order to the rear of linked-list queue
void AddOrderToBack(Order **orders, Order *order) {
    order->next = NULL;

    while (*orders != NULL) {
        orders = &(*orders)->next;
    }

    *orders = order;
}
