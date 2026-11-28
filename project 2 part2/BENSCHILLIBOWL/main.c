
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <assert.h>

#include "BENSCHILLIBOWL.h"

#define BENSCHILLIBOWL_SIZE 100
#define NUM_CUSTOMERS 90
#define NUM_COOKS 10
#define ORDERS_PER_CUSTOMER 3
#define EXPECTED_NUM_ORDERS (NUM_CUSTOMERS * ORDERS_PER_CUSTOMER)

BENSCHILLIBOWL *bcb;

void* BENSCHILLIBOWLCustomer(void* tid) {
    int customer_id = (int)(long)tid;

    for (int i = 0; i < ORDERS_PER_CUSTOMER; i++) {
        Order *order = malloc(sizeof(*order));
        assert(order != NULL);

        order->menu_item = PickRandomMenuItem();
        order->customer_id = customer_id;
        order->order_number = 0;
        order->next = NULL;

        AddOrder(bcb, order);
    }
    return NULL;
}

void* BENSCHILLIBOWLCook(void* tid) {
    int cook_id = (int)(long)tid;
    int orders_fulfilled = 0;

    while (1) {
        Order *order = GetOrder(bcb);

        if (order == NULL) {
            break;
        }

        // Fulfill the order
        orders_fulfilled++;

        free(order);
    }

    printf("Cook #%d fulfilled %d orders\n",
           cook_id, orders_fulfilled);

    return NULL;
}

int main(void) {
    pthread_t customers[NUM_CUSTOMERS];
    pthread_t cooks[NUM_COOKS];

    srand((unsigned int)time(NULL));

    // Open restaurant
    bcb = OpenRestaurant(
        BENSCHILLIBOWL_SIZE,
        EXPECTED_NUM_ORDERS
    );

    // Create cook threads
    for (long i = 0; i < NUM_COOKS; i++) {
        assert(pthread_create(
            &cooks[i],
            NULL,
            BENSCHILLIBOWLCook,
            (void *)i
        ) == 0);
    }

    // Create customer threads
    for (long i = 0; i < NUM_CUSTOMERS; i++) {
        assert(pthread_create(
            &customers[i],
            NULL,
            BENSCHILLIBOWLCustomer,
            (void *)i
        ) == 0);
    }

    // Wait for customers
    for (int i = 0; i < NUM_CUSTOMERS; i++) {
        pthread_join(customers[i], NULL);
    }

    // Wait for cooks
    for (int i = 0; i < NUM_COOKS; i++) {
        pthread_join(cooks[i], NULL);
    }

    // Close restaurant
    CloseRestaurant(bcb);

    return 0;
}
