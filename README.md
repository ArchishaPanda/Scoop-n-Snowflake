# Scoop-n-Snowflake
Contains a simulation of a working ice-cream parlour

## Implementation

In my implementation, I have a thread for every machine and every customer.

1. Every customer is simulated using a thread. The thread begins by checking if the number of customers in the parlour currently are greater than or equal to K (limit of the parlour). If the limit will be exceeded, the customer is simply sent back printing a message that "The parlour is full".

2. The thread then checks if all the orders of the customer can be fulfilled given the topping constraint. We need not check for machines as the customers can wait infinitely for their order as per the question. 

    Note: I am not decreasing the quantity of toppings while checking for availability as that would mean reserving the toppings for the customer. The topping is decremented only when the icecream is actually prepared by some machine. However there is a possiblility that by then some other order was processed and the toppings were used. In such a case also, the customer will be sent back as partial orders are not allowed. To achieve this, the check is being peformed again before a machine accepts the order.

3. If toppings are available the orders of the customer are enqueued onto a global queue maintaining all orders. Since this is a global queue and we would not want machines to consume from an empty queue, we have a semaphore (counting semaphore) for the queue. Every time we enqueue, we call sem_post and while dequeing we call sem_wait.

4. If topping are not available the customer is sent back and thread is exited.

5. Similar to customers, every machine is alos a thread. The machine thread accepts orders from the order queue. It checks ingredient availability, machine availability and whether the machine can complete the order before accepting the order. In case of ingredient unavailability, the customer is sent back and thus all his orders are removed from the queue. In case that particular machine cannot complete the order, the order remains in the queue to be taken up by some other machine.

6. The machine continues looking for orders till its stop time. When it finds an order, the order is first removed from the queue. The wait time of machine is calculated by 'next_order->start - machine->latest_completed'. Then the semaphore for machine is checked and the order is sent for preparation. 

7. After the order is prepared, the prep_time is added to the runtime of the machine. If there are no more orders left, we can break out of the loop, sleep till machine stop time and then exit the thread.

8. In the prepare_icecream function, we first acquire the cust_lock as multiple machine threads might be acting on different orders of the customer. Each thread involves operations like updating number_of_orders_completed and wait_time. Thus only one thread must have access to customer at a time.

9. Similarly multiple threads can try to decrement the quantity of topping, for every topping struct we have a lock.

10. For preparing the icecream, we first derease all the topping going to be used, prepare the icecream, free the machine, update the last_completed of the machine, and post the cust_lock. Now check if all orders of the customer has been fulfilled, in this case the customer will exit.

11. In case all the machines have stopped running, all the remaining orders are sent back and the parlour is closed.

## Minimizing Incomplete Orders

* Describe your approach to redesign the simulation to minimize incomplete orders, given that incomplete orders can impact the parlor’s reputation.

        In the problem statement, the factors that are limiting a order from getting prepared is the machine runtime and topping quantity.
        
        A suitable policy to minimise incomplete orders could be to choose the order with minimum toppings required from the available orders and reserve the ingredients for that order, thus maximising number of orders with available ingredients. Allowing partial prders (Example: Serving 1 out of 2 ice creams ordered) can also be beneficial and reduce the number of incomplete orders as a whole. 

        To effectively use machine runtimes in the direction of minimising incomplete orders, we can choose set of orders (disjoint and with minimum waits) that will mostly utilise the runtime of machine and assign that specific set to the machine. This set will be dynamically updated as customers come in with new orders. 

        In the current implementation, we are using FCFS for assigning orders to machines. This results in a situation where maybe 2 orders could be completed by the machine but due to longer order being scheduled first it completes only one order. This can be avoided using Shortest Time To Completion First while scheduling the orders on a particular machine main idea being machine should become free as soon as possible.



## Ingredient Replenishment
* Assuming ingredients can be replenished by contacting the nearest supplier, outline how you would adjust the parlour order acceptance/rejection process based on ingredient availability.

        For implementing ingredient replenishment, we can have separate threads for each ingredient. We need to set up a threshold. When the quantity of the topping goes below this threshold, the nearest supplier is contacted and the topping is replenished in the parlour. While this process occurs, a lock will be acquired so that at the same time no machine thread checks and decrements the quantity. 

        We can also have a cindition variable say replenishing for every topping. When this replenishing thread called the supplier we can sem_post the condition variable 'replenishing' indicating the topping has been replenished.

        If a customer's order is being rejected due to shortage of topping, we can call sem_wait on repleninshing condition variable of that topping i.e ask the customer wait till the topping becomes available.

        Once the topping is available we prepare the order and serve the customer. This will also minimise the number of incomplete orders in the parlour.

## Unserviced Orders
* Suggest ways by which we can avoid/minimise the number of unserviced orders or customers having to wait until the parlor closes.

        1. Allow partial orders :
            Instead of completely rejecting the customer even if one 1 order cannot be prepared, serve the customers with the remaining orders so that they do not completely waste their time waiting till the state of the parlour becomes such that their entire order can be prepared.

        2. Change machine constraints:
            Another method would be to increase the runtimes of machines thus allowing more orders to be picked up. If running hours is a restriction, we can dynamically run the machines according to the customer order requirement scenario in the parlour at the present state. 
            
        For example: If a machine is processing an order and another order comes only then start the second machine rather than wasting the runtime of machine 2 waiting for incoming orders.

        This method will require mechanism to switch off the machines in between when orders are not present. This will also ensure energy efficiency in the parlour. The machine can then be switched on when orders start flooding in.

        3. Change order scheduling policy:
            Scheduling orders according to shortest time required will allow all machine runtimes to be used most effectively. The main idea that makes this policy work is that it ensures the machine is free as soon as possible for next orders.
