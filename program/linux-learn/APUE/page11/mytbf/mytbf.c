#include "mytbf.h"
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <unistd.h>
#include <time.h>
#include <string.h>
#include <pthread.h>

typedef struct {
    int cps;//速率，
    int token;//token数量，每次增加cps的字节数
    int burst;//token的最大值
    int pos;
} mf_t;

//令牌桶
mf_t *mf_buf[MYTBF_BUFSIZ];
static pthread_mutex_t mtx[MYTBF_BUFSIZ];

static int get_free_pos();
static int min(const int x,const int y);
static void *th_handler(void *);
static int max(const int x,const int y);
static void init_tbf(void);
static int init;

static pthread_t trd;
static pthread_mutex_t run_mtx = PTHREAD_MUTEX_INITIALIZER;
static volatile int running = 1;

mytbf_t *mytbf_init(int cps,int burst){
    mf_t *mf;
    int pos;

    //初始化线程与定时任务
    if(!init){
        init = 1;
        init_tbf();
    }

    //获取桶的空余位置
    if((pos = get_free_pos()) == -1)
        return NULL;
    //有空余位置，申请空间，准备放入桶
    mf = malloc(sizeof(mf_t));
    if(mf == NULL)
        return NULL;

    //初始化令牌结构体
    mf -> cps = cps;
    mf -> burst = burst;
    mf -> token = 0;
    mf -> pos = pos;

    //结构体入桶
    pthread_mutex_lock(mtx + pos);
    mf_buf[pos] = mf;
    pthread_mutex_unlock(mtx + pos);

    return mf;
}

int mytbf_fetch(mytbf_t* mbf,int maxsize){
    int ret;
    mf_t *mf = (mf_t*) mbf;
    if(maxsize <= 0)
    {
        errno = EINVAL;
        return - 1;
    }

    //加锁，获取token
    pthread_mutex_lock(mtx + mf->pos);
    while(mf -> token == 0)
    {
        pthread_mutex_unlock(mtx + mf->pos);
        sched_yield();
        pthread_mutex_lock(mtx + mf->pos);
    }

    ret = min(mf -> token,maxsize);
    mf->token -= ret;
    pthread_mutex_unlock(mtx + mf->pos);

    return ret; 
}

int mytbf_return(mytbf_t* mbf,int returnval){
    mf_t* mf = (mf_t*) mbf;
    if(returnval <= 0){
        errno = EINVAL;
        return -1;
    }

    pthread_mutex_lock(mtx + mf->pos);
    mf -> token =  min(returnval + mf -> token,
            mf -> burst);
    pthread_mutex_unlock(mtx + mf->pos);

    return 0;
}

int mytbf_destory(mytbf_t* mbf){
    int pos = ((mf_t*)mbf) -> pos;

    pthread_mutex_lock(mtx + pos);//加锁，将数组那个位置置NULL
    mf_buf[pos] = NULL;
    pthread_mutex_unlock(mtx + pos);

    free(mbf);
    return 0;
}


static void *th_handler(void* arg){
    int i;
    struct timespec ctime;
    ctime.tv_sec = 1;
    ctime.tv_nsec = 0;

    pthread_mutex_lock(&run_mtx);
    while(running)
    {
        pthread_mutex_unlock(&run_mtx);

        for(i = 0;i < MYTBF_BUFSIZ;++i){
            pthread_mutex_lock(mtx + i);
            if(mf_buf[i])
                mf_buf[i]->token = min(mf_buf[i]->burst,
                        mf_buf[i]->token + mf_buf[i]->cps);
            pthread_mutex_unlock(mtx + i);
        }

        nanosleep(&ctime,NULL);
        //再次给running加锁
        pthread_mutex_lock(&run_mtx);
    }
    pthread_mutex_unlock(&run_mtx);
    pthread_exit(NULL);
}

static void destory_tbf(void){
    int i;
    pthread_mutex_lock(&run_mtx);
    running = 0;
    pthread_mutex_unlock(&run_mtx);

    //回收线程TCB
    pthread_join(trd,NULL);

    //释放令牌桶内的结构体
    for(i = 0;i < MYTBF_BUFSIZ;++i)
    {   
        free(mf_buf[i]);
        mf_buf[i] = NULL;
    }
       
    //销毁互斥锁
    for(i = 0;i < MYTBF_BUFSIZ;++i)
        pthread_mutex_destroy(mtx + i);

    pthread_mutex_destroy(&run_mtx);
}

static void init_tbf(void){
    int i;
    //初始化互斥锁数组
    for(i = 0;i < MYTBF_BUFSIZ ;++i)
        pthread_mutex_init(mtx + i,NULL);

    //创建1个线程，新线程执行计时、加token的任务
    pthread_create(&trd,NULL,th_handler,NULL);

    //增加钩子函数，当进程退出时执行卸载功能
    atexit(destory_tbf);
    return;
}

static int max(const int x,const int y){
    return x >= y ? x : y;
}

static int min(const int x,const int y){
    return x <= y ? x : y;
}

static int get_free_pos(){
    int i;
    for(i = 0;i < MYTBF_BUFSIZ;++i){
        pthread_mutex_lock(mtx + i);
        if(mf_buf[i] == NULL)
        {
            pthread_mutex_unlock(mtx + i);
            break;
        }
        pthread_mutex_unlock(mtx + i);
    }
    if(i < MYTBF_BUFSIZ)
        return i;
    errno = ENOBUFS;
    return -1;
}
