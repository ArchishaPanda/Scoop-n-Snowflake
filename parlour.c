#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <string.h>
#include <unistd.h>

#define YELLOW "\x1b[33m"
#define WHITE "\x1b[0m"
#define CYAN "\x1b[36m"
#define BLUE "\x1b[34m"
#define GREEN "\x1b[32m"
#define RED "\x1b[31m"
#define BROWN "\033[0;38;2;139;69;19m"
#define ORANGE "\e[38;2;255;85;0m"
#define PURPLE "\x1b[35m"

#define MAX_ORDERS 100
#define MAX_CUSTOMERS 100
#define MAX_TARR 100


struct icecream_machine{
    int machine_number;
    int tm_start;
    int tm_stop;
    int free;
    int ready;
    int runtime;
    int latest_completed;
};

struct icecream_flavor{
    char flavor[100];
    int t_f;
};

struct icecream_topping{
    char topping[100];
    int q_t;
    int for_checking;
};

struct order{
    int customer;
    int icecream_num;
    char food[256];
    int start;
    int wait_time;
};

struct customer{
    int index;
    int t_arr;
    int num_orders;
    int wait_time;
    int orders_completed;
    struct order all_orders[MAX_ORDERS];
    sem_t cust_lock;
};

struct node 
{
    struct order* data;
    struct node* next;
};

struct queue 
{
    struct node* front;
    struct node* rear;
};

int max(int a,int b)
{
    if(a>b)
    return a;
    else 
    return b;
}

struct queue* initializeQueue() 
{
    struct queue* q = (struct queue*)malloc(sizeof(struct queue));
    q->front = NULL;
    q->rear = NULL;
    return q;
}

int isEmpty(struct queue* q) 
{
    return q->front == NULL;
}

struct node* createNode(struct order* data) 
{
    struct node* newNode = (struct node*)malloc(sizeof(struct node));
    if (newNode == NULL) 
    {
        perror("Memory allocation error");
        exit(EXIT_FAILURE);
    }
    newNode->data = data;
    newNode->next = NULL;
    return newNode;
}

void enqueue(struct queue* q, struct order* data) 
{
    struct node* newNode = createNode(data);
    if (isEmpty(q)) 
    {
        q->front = q->rear = newNode;
        
    } 
    else 
    {
        q->rear->next = newNode;
        q->rear = newNode;
    }
}

struct order* dequeue(struct queue* q) 
{
    if (isEmpty(q)) 
    {
        fprintf(stderr, "Queue is empty\n");
        exit(EXIT_FAILURE);
    }

    struct node* temp = q->front;
    struct order* data = temp->data;

    q->front = q->front->next;
    free(temp);

    // If the last element is removed, update rear
    if (q->front == NULL) 
    {
        q->rear = NULL;
    }

    return data;
}

struct order* peekQueue(struct queue* q)
{
    return q->front->data;
}

sem_t* machines;
sem_t QueueCV;
pthread_mutex_t topping_lock;

int count_customers_in_parlour = 0;
int total_orders = 0;
int in_parlour = 0;

int N,K,F,T;
struct icecream_machine** all_machines;
struct icecream_flavor** all_flavors;
struct icecream_topping** all_toppings;
struct customer** all_customers;  
struct order** orders;

struct queue* Q;

int comparator(const void* a,const void* b)
{
    struct customer* customer1 = (*((struct customer**)a));
    struct customer* customer2 = (*((struct customer**)b));

    if(customer1->t_arr > customer2->t_arr)
    return 1;
    else if (customer1->t_arr < customer2->t_arr)
    return -1;
    else
    {
        if(customer1->index > customer2->index)
        return 1;
    }
}

void initialise_icecream_machines()
{
    all_machines = (struct icecream_machine**)malloc(sizeof(struct icecream_machine*)*N);
    for(int i=0;i<N;i++)
    {
        all_machines[i]=(struct icecream_machine*)malloc(sizeof(struct icecream_machine));
        all_machines[i]->machine_number = i+1;
        all_machines[i]->free = 1;
        all_machines[i]->ready = 0;
        all_machines[i]->runtime = 0;
        
        scanf("%d %d",&all_machines[i]->tm_start,&all_machines[i]->tm_stop);
        all_machines[i]->latest_completed = all_machines[i]->tm_start;
    }
}

void initialise_flavors()
{
    all_flavors = (struct icecream_flavor**)malloc(sizeof(struct icecream_flavor*)*F);
    for(int i=0;i<F;i++)
    {
        all_flavors[i]=(struct icecream_flavor*)malloc(sizeof(struct icecream_flavor));
        scanf("%s %d",all_flavors[i]->flavor,&all_flavors[i]->t_f);
    }
}

void initialise_toppings()
{
    all_toppings = (struct icecream_topping**)malloc(sizeof(struct icecream_topping*)*T);
    for(int i=0;i<T;i++)
    {
        all_toppings[i]=(struct icecream_topping*)malloc(sizeof(struct icecream_topping));
        scanf("%s %d",all_toppings[i]->topping,&all_toppings[i]->q_t);
        all_toppings[i]->for_checking = all_toppings[i]->q_t;
    }
}

void initialise_customers()
{
    all_customers = (struct customer**)malloc(sizeof(struct customer*)*MAX_CUSTOMERS);
    for(int i=0;i<MAX_CUSTOMERS;i++)
    {
        all_customers[i]=(struct customer*)malloc(sizeof(struct customer));
        all_customers[i]->index = MAX_CUSTOMERS;
        all_customers[i]->t_arr = MAX_TARR;
        all_customers[i]->orders_completed = 0; 
        sem_init(&all_customers[i]->cust_lock,0,1);
    }
}

void get_customer_orders()
{
    int c,arrival_time,number_of_orders;
    char input_line[10];
    while(1)
    {     
        fgets(input_line,sizeof(input_line),stdin);
        input_line[strlen(input_line)-1]='\0';

        if (strncmp(input_line, "stop",4) == 0) 
        {
            break;
        }

        sscanf(input_line,"%d %d %d", &c, &arrival_time,&number_of_orders);

        total_orders += number_of_orders;

        all_customers[count_customers_in_parlour]->index = c;
        all_customers[count_customers_in_parlour]->num_orders = number_of_orders;
        all_customers[count_customers_in_parlour]->t_arr = arrival_time; 

        char order[256];

        for(int i=0;i<number_of_orders;i++)
        {
            fgets(order,sizeof(order),stdin);
            order[strlen(order)-1]='\0';
            strcpy(all_customers[count_customers_in_parlour]->all_orders[i].food,order);
            all_customers[count_customers_in_parlour]->all_orders[i].icecream_num = i+1;
            all_customers[count_customers_in_parlour]->all_orders[i].start = -1;
            all_customers[count_customers_in_parlour]->all_orders[i].customer = c;
            all_customers[count_customers_in_parlour]->all_orders[i].wait_time = 0;
        }
        count_customers_in_parlour++;        
    }
}

void initialise_all_machines_semaphores()
{
    machines = (sem_t*)malloc(sizeof(sem_t)*N);
    for(int i=0;i<N;i++)
    {
        sem_init(&machines[i], 0, 1);
    }
}

void print_customer_order(struct customer* cust)
{
    printf(YELLOW "Customer %d orders %d ice creams" WHITE "\n",cust->index,cust->num_orders);
    for(int i=0;i<cust->num_orders;i++)
    {
        printf(YELLOW "Ice cream %d: %s" WHITE "\n",i+1,cust->all_orders[i].food);
    }
}

int count_tokens_in_string(char* order)
{
    char copy[256];
    strcpy(copy,order);
    int count_tokens = 0;
    char* token = strtok(copy," ");
    while(token != NULL)
    {
        count_tokens++;
        token = strtok(NULL," ");
    }
    return count_tokens;
}

int get_index_of_topping(char* topping)
{
    for(int i=0;i<T;i++)
    {
        if(strcmp(all_toppings[i]->topping,topping)==0)
        {
            return i;
        }
    }
    return -1;
}

void reduce_single_topping_quantity(char* topping)
{
    int index = get_index_of_topping(topping);

    pthread_mutex_lock(&topping_lock);
    if(all_toppings[index]->q_t != -1)
    {
        all_toppings[index]->q_t --;
    }    
    pthread_mutex_unlock(&topping_lock);
}

int find_time_to_prepare(char* order)
{
    char copy[256];
    strcpy(copy,order);
    char* token = strtok(copy," ");
    for(int i=0;i<F;i++)
    {
        if(strcmp(all_flavors[i]->flavor,token)==0)
        {
            return all_flavors[i]->t_f;
        }
    }
}

int check_if_toppings_available(struct customer* cust)
{
    int* count_of_every_topping_for_this_cust = (int*)calloc(T,sizeof(int));

    for(int i=0 ; i<cust->num_orders ; i++)
    {
        struct order to_check = cust->all_orders[i];
    
        char order[256];
        char copy[256];
        strcpy(order,to_check.food);
        strcpy(copy,order);

        int count_tokens = count_tokens_in_string(order);

        char icecream_desc[count_tokens][50];
        int index = 0;

        char* tok = strtok(copy," ");
        while(tok != NULL)
        {
            strcpy(icecream_desc[index++],tok);
            tok = strtok(NULL," ");
        }

        int index_i;
        for(int i=1;i<count_tokens;i++)
        {
            index_i = get_index_of_topping(icecream_desc[i]);
            count_of_every_topping_for_this_cust[index_i]++;
        }
    }

    for(int i=0;i<T;i++)
    {
        if(count_of_every_topping_for_this_cust[i] > all_toppings[i]->q_t && all_toppings[i]->q_t != -1)
        {
            return -1;
        }
    }
    return 1; 
}

void prepare_icecream(int machine_index,struct order* cust_order)
{
    all_machines[machine_index]->free = 0;

    int cust_in;
    for(int i=0;i<count_customers_in_parlour;i++)
    {
        if(all_customers[i]->index == cust_order->customer)
        {
            cust_in = i;
            break;
        }
    }

    struct customer* cust = all_customers[cust_in];

    sem_wait(&cust->cust_lock);

    // sem_wait(&machines[machine_index]);

    printf(CYAN "Machine %d starts preparing ice cream %d of customer %d at %d second(s)" WHITE "\n",all_machines[machine_index]->machine_number,cust_order->icecream_num,cust_order->customer,cust_order->start);
         
    char order[256];
    char copy[256];
    strcpy(order,cust_order->food);
    strcpy(copy,order);

    int count_tokens = count_tokens_in_string(order);

    char icecream_desc[count_tokens][50];
    int index = 0;

    char* tok = strtok(copy," ");
    while(tok != NULL)
    {
        strcpy(icecream_desc[index++],tok);
        tok = strtok(NULL," ");
    }

    char flavor[50];
    strcpy(flavor,icecream_desc[0]);

    for(int i=1;i<count_tokens;i++)
    {
        reduce_single_topping_quantity(icecream_desc[i]);
    }

    int prep_time = find_time_to_prepare(cust_order->food);
    sleep(prep_time);

    int done_time = cust_order->start + prep_time;

    printf(BLUE "Machine %d completes preparing ice cream %d of customer %d at %d second(s)" WHITE "\n",all_machines[machine_index]->machine_number,cust_order->icecream_num,cust_order->customer,done_time);
   
    all_machines[machine_index]->free = 1;
    all_machines[machine_index]->latest_completed = done_time;    
   
    cust->orders_completed ++;
    
    sem_post(&cust->cust_lock);

    if(cust->orders_completed == cust->num_orders)
    {
        printf(GREEN "Customer %d has collected their order(s) and left at %d second(s)" WHITE "\n",cust->index,done_time);
        in_parlour --;
    }     
}

void* customer_thread(void* arg)
{
    struct customer* customer = (struct customer*)arg;
    sleep(customer->t_arr);

    if(in_parlour >= K)
    {
        printf("Customer %d was sent back as the parlour was full\n",customer->index);
        pthread_exit(NULL);
    }

    in_parlour++;

    
    printf("Customer %d enters at %d second(s)\n",customer->index,customer->t_arr);
    print_customer_order(customer); 

    int ing_available;
    
    ing_available = check_if_toppings_available(customer);

    if(ing_available == -1)
    {
        printf(RED "Customer %d left at %d second(s) with an unfulfilled order" WHITE "\n",customer->index,customer->t_arr);
        in_parlour--;
        pthread_exit(NULL);
    }
    
    for(int i=0;i<customer->num_orders;i++)
    {
        enqueue(Q,&customer->all_orders[i]);       
        sem_post(&QueueCV);
    }
    pthread_exit(NULL);
}

void* machine_thread(void* arg)
{
    struct icecream_machine* machine = (struct icecream_machine*)arg;
    sleep(machine->tm_start);

    machine->ready = 1;

    printf(ORANGE "Machine %d has started working at %d second(s)" WHITE "\n",machine->machine_number,machine->tm_start);

    if(machine->machine_number == 1 && all_customers[0]->t_arr > machine->tm_start)
    sleep(all_customers[0]->t_arr - machine->tm_start);

    // int was_empty = 0;
    while(isEmpty(Q) && machine->runtime < (machine->tm_stop - machine->tm_start))
    {
        machine->runtime ++;
        sleep(1);
    }
    if(machine->runtime == (machine->tm_stop - machine->tm_start))
    {
        // sleep(machine->tm_stop - machine->tm_start);
        machine->ready = 0;
        printf(ORANGE "Machine %d has stopped working at %d second(s)" WHITE "\n",machine->machine_number,machine->tm_stop);
        pthread_exit(NULL);
    }    
   
    while(machine->runtime < (machine->tm_stop - machine->tm_start))
    {     
        sem_wait(&QueueCV);
        struct order* next_order = peekQueue(Q);
        sem_post(&QueueCV);

        if(machine->latest_completed == machine->tm_start)
        {
            next_order->start = max(machine->tm_start,all_customers[next_order->customer-1]->t_arr);
        }
        else
        {
            next_order->start = max(machine->latest_completed , all_customers[next_order->customer-1]->t_arr);
        }

        if(next_order->start == all_customers[next_order->customer - 1]->t_arr)
        {
            next_order->start ++;
        }
       

        int prep_time = find_time_to_prepare(next_order->food);
        
        struct customer* cust = all_customers[next_order->customer-1];

        //changed
        int should_prepare = check_if_toppings_available(cust);

        if(should_prepare == -1 && next_order->icecream_num == 1)
        {
            while(!isEmpty(Q) && peekQueue(Q)->customer == cust->index)
            {
                sem_wait(&QueueCV);
                dequeue(Q);
            }
            printf(RED "Customer %d left at %d second(s) with an unfulfilled order" WHITE "\n",cust->index,next_order->start);
            machine->runtime++;
            continue;
        }

        //changed ends

        if(machine->free == 1 && next_order->start + prep_time < machine->tm_stop)
        {
            sem_wait(&QueueCV);
            struct order* cust_order = dequeue(Q);

            if(machine->latest_completed != machine->tm_start)
            sleep(next_order->start - machine->latest_completed);
            
            sem_wait(&machines[machine->machine_number-1]);
            prepare_icecream(machine->machine_number-1,cust_order);
            sem_post(&machines[machine->machine_number-1]);
            
            machine->runtime += prep_time;

            if(isEmpty(Q))
            break;
        } 
        else
        {
            machine->runtime ++;
        }         
    }
    sleep(machine->tm_stop - machine->latest_completed);
    machine->ready = 0;

    printf(ORANGE "Machine %d has stopped working at %d second(s)" WHITE "\n",machine->machine_number,machine->tm_stop);
    pthread_exit(NULL);
}

int main()
{    
    scanf("%d %d %d %d",&N,&K,&F,&T);  

    initialise_icecream_machines();    
    initialise_flavors();    
    initialise_toppings(); 
    getchar();
    initialise_customers();       
    get_customer_orders();

    qsort(all_customers,K,sizeof(struct customer*),comparator);

    initialise_all_machines_semaphores();

    Q = initializeQueue();    

    printf(PURPLE "PARLOUR OPEN" WHITE "\n");

    pthread_t customer_threads[count_customers_in_parlour];
    pthread_t machine_threads[N];
    
    for(int i=0;i<N;i++)
    {
        pthread_create(&machine_threads[i],NULL,machine_thread,all_machines[i]);
    }

    for(int i=0;i<count_customers_in_parlour;i++)
    {
        pthread_create(&customer_threads[i],NULL,customer_thread,all_customers[i]);
    }
    
    for(int i=0;i<N;i++)
    {
        pthread_join(machine_threads[i],NULL);
    }

    for(int i=0;i<count_customers_in_parlour;i++)
    {
        pthread_join(customer_threads[i],NULL);
    }
    
    struct order* left_orders;
    if(!isEmpty(Q))
    {    
        left_orders = dequeue(Q);
        printf(RED "Customer %d was not serviced due to unavailability of machines" WHITE "\n",left_orders->customer);
        in_parlour--;

        if(!isEmpty(Q))
        {
            while(peekQueue(Q)->customer == left_orders->customer && !isEmpty(Q))
            {
                dequeue(Q);
            }  
        }                            
    }    
    printf(PURPLE "PARLOUR CLOSED" WHITE "\n");
}
