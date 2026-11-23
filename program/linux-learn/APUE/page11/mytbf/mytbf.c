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
    pthread_mutex_t mtx;
    pthread_cond_t con;
} mf_t;

//令牌桶
mf_t *mf_buf[MYTBF_BUFSIZ];
static pthread_mutex_t mf_mtx = PTHREAD_MUTEX_INITIALIZER;

static int get_free_pos_unlocked(void);
static int min(const int x,const int y);
static void *th_handler(void *);
static void init_tbf(void);
static pthread_once_t once_init = PTHREAD_ONCE_INIT;
static pthread_t trd;

mytbf_t *mytbf_init(int cps,int burst){
    mf_t *mf;
    int pos;

    //初始化线程与定时任务
    pthread_once(&once_init,init_tbf);

    mf = malloc(sizeof(mf_t));
    if(mf == NULL)
        return NULL;
    mf -> cps = cps;
    mf -> burst = burst;
    mf -> token = 0;

    //获取桶的空余位置
    pthread_mutex_lock(&mf_mtx);
    pos = get_free_pos_unlocked();
    if(pos == -1)
    {
        pthread_mutex_unlock(&mf_mtx);
        free(mf);
        return NULL;
    }

    //有空余位置，申请空间，准备放入桶
    //初始化令牌结构体
    mf -> pos = pos;
    pthread_mutex_init(&mf->mtx,NULL);
    pthread_cond_init(&mf->con,NULL);
    //结构体入桶
    mf_buf[pos] = mf;
    pthread_mutex_unlock(&mf_mtx);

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
    pthread_mutex_lock(&mf->mtx);
    while(mf -> token == 0)
        pthread_cond_wait(&mf->con,&mf->mtx);

    ret = min(mf -> token,maxsize);
    mf->token -= ret;
    pthread_mutex_unlock(&mf->mtx);
    return ret; 
}

int mytbf_return(mytbf_t* mbf,int returnval){
    mf_t* mf = (mf_t*) mbf;
    if(returnval <= 0){
        errno = EINVAL;
        return -1;
    }

    pthread_mutex_lock(&mf->mtx);
    mf -> token =  min(returnval + mf -> token,
            mf -> burst);
    pthread_mutex_unlock(&mf->mtx);
    pthread_cond_signal(&mf->con);
    return 0;
}

int mytbf_destory(mytbf_t* mbf){
    mf_t* mf = (mf_t*)mbf;
    int pos = mf -> pos;
    if(pos < 0)
    {
        errno = EINVAL;
        return -1;
    }
    pthread_mutex_lock(&mf_mtx);
    //加锁，将数组那个位置置NULL
    pthread_mutex_destroy(&mf->mtx);
    pthread_cond_destroy(&mf->con);
    free(mbf);
    mf_buf[pos] = NULL;
    pthread_mutex_unlock(&mf_mtx);
    return 0;
}


static void *th_handler(void* arg){
    int i;
    struct timespec ctime;
    ctime.tv_sec = 1;
    ctime.tv_nsec = 0;

    while(1)
    {
        pthread_mutex_lock(&mf_mtx);
        for(i = 0;i < MYTBF_BUFSIZ;++i)
        {
            if(!mf_buf[i])
                continue;
            pthread_mutex_lock(&mf_buf[i]->mtx);
            mf_buf[i]->token = min(mf_buf[i]->burst,
                        mf_buf[i]->token + mf_buf[i]->cps);
            pthread_mutex_unlock(&mf_buf[i]->mtx);
            pthread_cond_signal(&mf_buf[i]->con);
        }
        pthread_mutex_unlock(&mf_mtx);
        nanosleep(&ctime,NULL);
    }
    pthread_exit(NULL);
}

static void destory_tbf(void){
    int i,err;
    
    if(err = pthread_cancel(trd))
    {
        fprintf(stderr,"%s\n",strerror(err));
        exit(1);
    }

    //回收线程TCB
    pthread_join(trd,NULL);

    //释放令牌桶内的结构体,因为线程全部回收完成，所以到这里就不需要加锁
    for(i = 0;i < MYTBF_BUFSIZ;++i)
    {   
        if(!mf_buf[i])
            continue;
        pthread_mutex_destroy(&mf_buf[i]->mtx);
        pthread_cond_destroy(&mf_buf[i]->con);
        free(mf_buf[i]);
        mf_buf[i] = NULL;
    }

    pthread_mutex_destroy(&mf_mtx);
}

static void init_tbf(void){

    //创建1个线程，新线程执行计时、加token的任务
    pthread_create(&trd,NULL,th_handler,NULL);

    //增加钩子函数，当进程退出时执行卸载功能
    atexit(destory_tbf);
    return;
}

static int min(const int x,const int y){
    return x <= y ? x : y;
}

static int get_free_pos_unlocked(void){
    int i;
    for(i = 0;i < MYTBF_BUFSIZ;++i){
        if(mf_buf[i] == NULL)
            break;
    }
    if(i < MYTBF_BUFSIZ)
        return i;
    errno = ENOBUFS;
    return -1;
}
