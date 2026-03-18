#define _POSIX_C_SOURCE 200809L

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define ERR(source) \
    (fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), perror(source), kill(0, SIGKILL), exit(EXIT_FAILURE))

#define MAX_GRAPH_NODES 32
#define MAX_PATH_LENGTH (2 * MAX_GRAPH_NODES)

#define FIFO_NAME "/tmp/colony_fifo"

static int read_fd;
volatile sig_atomic_t stop_work;

typedef struct node{
    int neighbours[MAX_GRAPH_NODES];
    int neighbours_num;
    int pipe[2];
} node_t;

typedef struct graph{
    node_t nodes[MAX_GRAPH_NODES];
    int node_num; 
} graph_t;
int set_handler(void (*f)(int), int sig)
{
    struct sigaction act = {0};
    act.sa_handler = f;
    if (sigaction(sig, &act, NULL) == -1)
        return -1;
    return 0;
}
void sig_handler(int signal){
    if(signal== SIGINT){
        stop_work = 1;
        close(read_fd);
    }
}
void msleep(int ms)
{
    struct timespec tt;
    tt.tv_sec = ms / 1000;
    tt.tv_nsec = (ms % 1000) * 1000000;
    while (nanosleep(&tt, &tt) == -1)
    {
    }
}

void usage(int argc, char* argv[])
{
    printf("%s graph start dest\n", argv[0]);
    printf("  graph - path to file containing colony graph\n");
    printf("  start - starting node index\n");
    printf("  dest - destination node index\n");
    exit(EXIT_FAILURE);
}



graph_t read_graph(char* name){
    FILE* f1 = fopen(name,"r");
    if(f1==NULL){
        ERR("fopen");
    }

    graph_t graph;

    //fscanf zwraca liczbe przeczytanych znakow (size)
    if(fscanf(f1, "%d",&graph.node_num)!=1){
        ERR("fscanf");
    }

    while(1){
        int from;
        int to;

        if(fscanf(f1, "%d %d", &from, &to)!=2){
            break;
        }

        node_t* node_ptr = &graph.nodes[from];
        node_ptr->neighbours[node_ptr->neighbours_num] = to;
        node_ptr->neighbours_num++;
    }
    fclose(f1);
    return graph;
}

void child_work(node_t* node, int num){
    printf("{%d}: { ", num);
    for(int i =0; i<node->neighbours_num;i++){
        printf("%d ",node->neighbours[i]);
    }
    printf("}\n");
}


int main(int argc, char* argv[])
{
    set_handler(SIG_IGN, SIGINT);
    if (argc != 4)
        usage(argc, argv);

    char* name = argv[1];
    int start = atoi(argv[2]);
    int dest = atoi(argv[3]);

    graph_t graph = read_graph(name);

    for(int i =0;i<graph.node_num;i++){
        if(pipe(graph.nodes[i].pipe)==-1){ //tworzenie pipe dla kazdego noda
            ERR("pipe");
        }
    }

    //petla tworzaca proces dla kazdego noda
    for(int i =0;i<graph.node_num;i++){
        pid_t pid = fork();
        if(pid==-1){
            ERR("fork");
        }
        else if(pid==0){
            // tablica z deskryptorami (write) do wszystkich nodów (mrówek)
            int fd_w[MAX_GRAPH_NODES];
            for(int j = 0; i<graph.node_num;i++){
                if(i==j){
                    close(graph.nodes[i].pipe[1]);
                }
                else{
                    close(graph.nodes[j].pipe[0]);
                    fd_w[j] = graph.nodes[j].pipe[1];
                }
            }

            child_work(&graph.nodes[i],i);//kazde dziekco wykonuje swoja prace
            exit(EXIT_SUCCESS);
        }
        
    }

    while(wait(NULL) >0){} //proces czeka na wszystkie dzieci
    exit(EXIT_SUCCESS);
}


