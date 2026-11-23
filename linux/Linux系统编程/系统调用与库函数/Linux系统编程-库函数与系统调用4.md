### Linux系统编程-库函数与系统调用

- #### 注册主程序的终止处理函数：

  ```c
  #include <stdlib.h>
  /**
  	注册function，该函数在进程进入退出流程时(调用exit(3)或main函数return时)，通过exit(3)调用。
  	可注册多个函数，一个函数也可以注册多次，exit(3)都会统统调用，而且调用顺序与注册顺序相反。
  	注册终止处理程序的函数最多个数受 ATEXIT_MAX 影响，具体可使用sysconf(_SC_ATEXIT_MAX)查看（APUE 2.5章节）。
  	return：
  		成功：返回0
  		失败：返回非0.
  */
  int atexit(void (*function)(void));
  ```

  > 注意：
  >
  > 1、库函数 `exit(3)` 在进程退出时会先调用终止处理程序，也就是 `atexit(3)`注册的函数，再关闭进程未关闭的文件流，最后再调用系统调用函数: `_exit(2)` 或`_Exit(2)`退出。这是注册终止处理程序可行的前提。
  >
  > 2、所以如果进程退出时使用的是`_exit(2)`与`_Exit(2)`这两个系统调用函数，进程会直接退出，不会调用注册的函数。
  >
  > 3、至于信号引起的程序终止，需要具体查看信号处理以及后续过程，具体以是否调用`exit(3)`为准。比如：没有自定义注册`SIGINT`信号处理函数，当内核给进程发送该信号，执行完成中断处理流程后，调用的是内核态的`do_exit()`,而不是标准库函数`exit(3)`，此时`atexit(3)`无效；但如果自定义了该信号处理，后面自行调用`exit(3)`退出，`atexit(3)`有效。

  ##### demo:

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <unistd.h>
  static void e1(){
          fprintf(stdout,"进程[%d] 调用函数e1()\n",getpid());
  }
  
  static void e2(){
          fprintf(stdout,"进程[%d] 调用函数e2()\n",getpid());
  }
  
  int main(){
  
          if(atexit(e1))
                  fprintf(stderr,"register e1() error\n");
          if(atexit(e1))
                  fprintf(stderr,"register e1() error\n");
          if(atexit(e2))
                  fprintf(stderr,"register e2() error\n");
          fprintf(stdout,"主进程[%d]结束\n",getpid());
      
      	//1、调用exit(0)/return 0，执行顺序是：main()-> e2() -> e1() -> e1(),并且是同一个进程
      	//exit(0);
      	//return 0;
      
          //2、调用_exit(2)与_Exit(2)，不会执行e1()与e2()
          //_exit(0);
      
      	//3、死循环中按下CTRL+C，产生SIGINT信号，不会执行后面的exit(0)，e1()与e2()不会执行
          //while(1);
          //exit(0);
  }
  ```

  

- #### 函数之间的无条件跳转`setjmp(3)` / `longjmp(3)` :

  ```c
  #include <setjmp.h>
  /**
  	将调用时的运行环境信息（通常包括栈指针、指令指针，还可能包含其他寄存器值、信号掩码）保存到缓冲区 `env`，供后续 `longjmp()` 使用。
  	第一次调用 `setjmp()` 时，返回值是 `0`。
  	env： 要保存现场的缓冲区，建议设定为全局变量，这样多个函数之间可共用
  	return：
  		成功：第一次调用该函数时，返回值固定是0.
  			后续返回值根据longjmp(3)的第二个参数val决定：
  				val = 0 ： 返回1
  				val ！=0： 返回val
  		可以通过返回值来辨别从哪个函数跳转过来的
  */
  int setjmp(jmp_buf env);
  /**
  	可以设定是否保存进程的信号掩码。除此之外功能与setjmp(3)相同。
  	env：存放现场数据的缓冲区
  	savesigs：是否将进程的信号掩码保存到缓冲区
  		0：不保存，功能等价于setjmp(3)
  		非0：保存信号掩码。当使用siglongjmp(3)返回时，进程的信号掩码也会恢复到之前。
  */
  int sigsetjmp(sigjmp_buf env, int savesigs);
  
  /**
  	栈帧之间的跳转，并设定val，setjmp(3)那边作为返回值处理。
  	使用保存在 `env` 中的信息，将控制流切回到当初调用 `setjmp()` 的位置，并把栈 “回卷” 到 `setjmp()` 那一刻的状态。
  	env： setjmp(3)存放的栈的现场的缓冲区。
  	val：要传到setjmp(3)的值。
  */
  void longjmp(jmp_buf env, int val);
  //返回到sigsetjmp(3)位置，与这个函数绑定使用
  void siglongjmp(sigjmp_buf env, int val);
  ```

  > 1、如果要保存进程的信号掩码，不要使用 `setjmp(3)`，必须使用 `sigsetjmp(3)`。
  > 2、`setjmp(3)` 的功能是保存栈的状态到缓冲区，当调用 `longjmp(3)` 时，会把缓冲区中的栈信息覆盖到当前栈，调用之前的栈帧都会消失。
  >
  > 3、保存现场的数据：
  >
  > ​	已确定的是栈指针、`EIP`寄存器(也就是PC寄存器)、进程的信号掩码(使用 `sigsetjmp(3)` 时)；
  >
  > 4、不会保存的数据：
  >
  > ​	全局变量、静态区变量不会恢复(因为只会保存栈与PC相关信息)。
  >
  > 5、至于自动变量(`auto`显式或隐式声明的局部变量)，不同的系统可能会有不同的行为，如果要明确不回滚，可以使用`volatile`修饰。

  ###### demo:函数间的跳转示例

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <setjmp.h>
  //使用setjmp(3)、longjump(3)实现非局部跳转，也就是栈帧之间跳转
  jmp_buf jb;
  int cnt;	//分别定义静态变量、全局变量
  static int num;
  void f1(){
          fprintf(stdout,"f1() ...\n");
          longjmp(jb,1);
  }
  
  void f2(){
          fprintf(stdout,"f2() ...\n");
          longjmp(jb,2);
  }
  
  int main(){
          int ret;
          volatile int autonum = 100; //定义不让编译器优化的自动局部变量
          cnt += 20;
          num = 30;
          if(!(ret = setjmp(jb))){
                  //刚执行setjmp(3)保存现场,longjmp(3)还未被调用,返回值等于0
                  fprintf(stdout,"into the func...\n");
                  cnt += 1;
                  num += 1;
                  autonum += 1000;
                  f1();
          }else if(ret == 1){//从longjmp(3)设置值1那里跳转过来
                  fprintf(stdout,"从1那里跳转过来的...\n");
                  f2();
          }else {
                  fprintf(stdout,"从2那里跳转过来的..\n");
          }
          fprintf(stdout,"正在退出...\n");
          fprintf(stdout,"cnt = %d,num = %d,autonum = %d\n",cnt,num,autonum);
          exit(0);
  }
  ```

  输出结果：

  ```bash
  $ ./longjump
  
  into the func...	#第一次执行setjmp(3)
  f1() ...			#执行f1()
  从1那里跳转过来的...	#从f1()跳转到了main()函数的setjmp(3)位置，并且走ret == 1分支
  f2() ...			#进入f2()
  从2那里跳转过来的..		#从f2()跳转回来，走 ret == 2分支
  正在退出...
  cnt = 21,num = 31,autonum = 1100	#这三种变量恢复现场后不会回滚。
  ```

  

- #### 获取资源限制值：

  - **软限制（`rlim_cur，soft limit`）**：日常生效的警告 / 触发阈值，进程**自己可以把它调高，但最高不能超过硬限制**；超限会触发信号 / 失败。
  - **硬限制（`rlim_max，hard limit`）**：这是该资源的天花板，是软限制能到达的上限；**普通进程不能调高硬限制，只能降低硬限制，但是降低后就无法太高了，只有特权进程（`root/CAP_SYS_RESOURCE`）才可以抬高硬限制**。

  ```c
  #include <sys/resource.h>
  /**
  	根据资源类型获取进程所拥有的该资源当前值与最大值限制。
  	resource：资源类型，具体见下方表格
  	rlp：存放限制值的结构体地址，getrlimit(3)则会对结果回填，setrlimit(3)则会将该地址数据设置到环境。
  	return：
  		成功：0
  		失败：-1，填充errno
  */
  int getrlimit(int resource, struct rlimit *rlp);
  int setrlimit(int resource, const struct rlimit *rlp);
  
  typedef unsigned long rlim_t;
  struct rlimit {
      rlim_t rlim_cur;	//当前限制，也叫软限制
      rlim_t rlim_max;	//软限制的最大限度值，也叫硬限制(硬限制必须要不小于软限制)
  }
  ```

  资源类型：

  | 宏名            | 含义                                             | 单位 | 超限行为                                                     |
  | --------------- | ------------------------------------------------ | ---- | ------------------------------------------------------------ |
  | `RLIMIT_CORE`   | 进程可生成的 core 文件最大尺寸                   | 字节 | 限制值为 0：禁止生成 core 文件；超出上限时，core 文件写到该大小就停止 |
  | `RLIMIT_CPU`    | 进程最多可占用的 CPU 时长                        | 秒   | 超出上限发送 `SIGXCPU`；若进程捕获 / 忽略该信号，或该进程所有线程阻塞该信号，行为未定义 |
  | `RLIMIT_DATA`   | 进程数据段最大尺寸(`data+bss+heap`)              | 字节 | 超出时 `malloc()` 失败，`errno = ENOMEM`                     |
  | `RLIMIT_FSIZE`  | 进程可创建的单个文件最大尺寸                     | 字节 | write /truncate 将超限时，向线程发送 `SIGXFSZ`；线程阻塞该信号、或进程捕获 / 忽略该信号时，继续扩文件会失败，`errno = EFBIG` |
  | `RLIMIT_NOFILE` | 新分配文件描述符的上限（实际最大 fd = 该值 − 1） | 计数 | 超出时分配 fd 的函数失败，`errno = EMFILE`；限制一个进程持有的文件描述符总数 |
  | `RLIMIT_STACK`  | 初始线程栈的最大尺寸                             | 字节 | 实现不会自动把栈增长超过该限制；超限发送 `SIGSEGV`；若线程阻塞该信号，或进程捕获 / 忽略且未配置备用栈，发送信号前会将处置重置为 `SIG_DFL` |
  | `RLIMIT_AS`     | 进程整个地址空间可用内存上限                     | 字节 | 超出时 `malloc()`、`mmap()` 失败，`errno = ENOMEM`；同时栈的自动增长也会失效，并触发上面栈超限相关效果 |

  ***对于返回值，有以下情况：***

  ***1、如果返回值还没有限制，返回 `RLIM_INFINITY` .***

  ***2、如果返回值过大，以至于超过了软硬限制，返回 `RLIM_SAVED_MAX` 或 `RLIM_SAVED_CUR`***

  ***3、除以上情况，值正常返回。***

  ###### 对于设置值时：

  > 调用 `setrlimit()` 时：

  - 如果请求的新限制值是 `RLIM_INFINITY`：新限制设为「无限制」；
  - 否则，如果请求值是 `RLIM_SAVED_MAX`：新限制取对应的**已保存硬限制**；
  - 否则，如果请求值是 `RLIM_SAVED_CUR`：新限制取对应的**已保存软限制**；
  - 其余情况：直接使用传入的这个数值作为新限制。

  另外：如果对应的那条已保存限制可以无损存入 `rlim_t`，则该保存值会被这个新限制覆盖。

  > 除非之前某次 `getrlimit()` 在该资源上恰好返回过 `RLIM_SAVED_MAX` / `RLIM_SAVED_CUR`，否则你直接把限制设为这两个宏之一时，行为是未定义的。

  

  ###### demo：获取Linux系统下的限制值：

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <sys/resource.h>
  #include <setjmp.h>
  //getrlimit(3)函数的使用
  
  //使用了宏替换，将宏名与宏值一并带过去
  #define do_get(name) print_limit(#name,name)
  
  sigjmp_buf jb;
  
  void print_limit(char *name,int value);
  
  int main(){
          if(!sigsetjmp(jb,1)){
                  do_get(RLIMIT_AS);
                  do_get(RLIMIT_CORE);
                  do_get(RLIMIT_CPU);
                  do_get(RLIMIT_DATA);
                  do_get(RLIMIT_FSIZE);
                  do_get(RLIMIT_NOFILE);
                  do_get(RLIMIT_STACK);
  #ifdef  RLIMIT_MSGQUEUE
                  do_get(RLIMIT_MSGQUEUE);
  #endif
  
  #ifdef  RLIMIT_NICE
                  do_get(RLIMIT_NICE);
  #endif
  
  #ifdef  RLIMIT_NPROC
                  do_get(RLIMIT_NPROC);
  #endif
  
  #ifdef  RLIMIT_RSS
                  do_get(RLIMIT_RSS);
  #endif
  
  #ifdef  RLIMIT_SIGPENDING
                  do_get(RLIMIT_SIGPENDING);
  #endif
  
  #ifdef  RLIMIT_SWAP
                  do_get(RLIMIT_SWAP);
  #endif
          }else
                  fprintf(stderr,"getrlimit fail.\n");
          return 0;
  }
  
  void print_limit(char *name,int value){
          struct rlimit limit;
          if(getrlimit(value,&limit) < 0){
                  perror("getrlimit() error");
                  siglongjmp(jb,1);
          }
          fprintf(stdout,"%s  ",name);
          if(limit.rlim_cur == RLIM_INFINITY)
                  fprintf(stdout,"(unlimited)  ");
          else if(limit.rlim_cur == RLIM_SAVED_CUR)
                  fprintf(stdout,"(too big)  ");
          else
                  fprintf(stdout,"%lu  ",limit.rlim_cur);
  
          if(limit.rlim_max == RLIM_INFINITY)
                  fprintf(stdout,"(unlimited)  ");
          else if(limit.rlim_max == RLIM_SAVED_MAX)
                  fprintf(stdout,"(too big)  ");
          else
                  fprintf(stdout,"%lu  ",limit.rlim_max);
          fprintf(stdout,"\n");
          return;
  }
  ```

  输出结果：

  ```bash
  $ ./getrlimit
  
  RLIMIT_AS  (unlimited)  (unlimited)
  RLIMIT_CORE  0  (unlimited)
  RLIMIT_CPU  (unlimited)  (unlimited)
  RLIMIT_DATA  (unlimited)  (unlimited)
  RLIMIT_FSIZE  (unlimited)  (unlimited)
  RLIMIT_NOFILE  1024  1048576
  RLIMIT_STACK  8388608  (unlimited)
  RLIMIT_MSGQUEUE  819200  819200
  RLIMIT_NICE  0  0
  RLIMIT_NPROC  15115  15115
  RLIMIT_RSS  (unlimited)  (unlimited)
  RLIMIT_SIGPENDING  15115  15115
  ```

  ###### demo:设置栈大小,软限制为1M，硬限制为8M

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <sys/resource.h>
  //setrlimit(3)函数的使用
  int main(){
          //这里直接设置栈大小
          struct rlimit limit,r_limit;
          limit.rlim_cur = 1024 * 1024;
          //limit.rlim_max = RLIM_INFINITY;
          limit.rlim_max = 8 * 1024 * 1024;
          if(setrlimit(RLIMIT_STACK,&limit) < 0)
                  perror("setrlimit() error");
          //读取栈大小限制
          if(getrlimit(RLIMIT_STACK,&r_limit) < 0)
                  perror("getrlimit() error");
          //fprintf(stdout,"cur = %lu,max == unlimit ? %d\n",r_limit.rlim_cur,r_limit.rlim_max == RLIM_INFINITY);
          fprintf(stdout,"cur = %lu,max == %lu\n",r_limit.rlim_cur,r_limit.rlim_max);
          return 0;
  }

- #### 加密函数crypt(3):

  ```c
  #define _XOPEN_SOURCE       /* See feature_test_macros(7) */
  #include <unistd.h>
  /**
  	给输入口令按照某个salt进行加密。返回密文。
  	key：真实口令
  	salt：是从集合 `[a–zA–Z0–9./]` 中选出的一个两字符字符串。该串用于把算法扰动为 4096 种不同变体之一。
  	关于salt的构成参考下面的描述。
  	return:
  		成功：加密后的字符串
  		失败：NULL，填充errno
  */
  char *crypt(const char *key, const char *salt);
  
  #define _GNU_SOURCE         /* See feature_test_macros(7) */
  #include <crypt.h>
  
  char *crypt_r(const char *key, const char *salt,
               struct crypt_data *data);
  
  Link with -lcrypt.
  ```

  ###### salt：

  glibc2 版本的该函数额外支持多种哈希算法。
  如果传入的 salt 是以 `$id$` 开头、并以 `$` 收尾的字符串：

  ```
  $id$salt$encrypted
  ```

  则不会使用老式 DES 流程；`id` 用来指定采用哪一种算法，同时决定后续串如何解析。支持的 id：

  表格

  | ID   | 算法                                                      |
  | ---- | --------------------------------------------------------- |
  | 1    | MD5                                                       |
  | 2a   | Blowfish（主线 glibc 原生不支持，仅部分发行版打补丁加入） |
  | 5    | SHA‑256（glibc 2.7 起）                                   |
  | 6    | SHA‑512（glibc 2.7 起）                                   |

  因此 `$5$salt$encrypted` 代表 SHA‑256 口令哈希，`$6$salt$encrypted` 代表 SHA‑512。

  这里的 salt，指 `$id$` 之后最多 16 个字符。`encrypted` 段才是最终算出的哈希摘要。这一段长度固定：

  - MD5：22 字符
  - SHA‑256：43 字符
  - SHA‑512：86 字符

  salt 和 encrypted 部分的字符都取自集合 `[a–zA–Z0–9./]`。在 `MD5`、`SHA` 这几套实现里，**整个口令都会参与计算**，不再像老 DES crypt 那样只取前 8 字节。

- #### 暂时关闭终端回显功能，以指定方式显示内容：

  ```c
  #include <unistd.h>
  /**
  	显示prompt内容的提示，阻塞等待终端输入内容，不显示键入内容，返回键入的内容。相较于gets(3)，多了提示字符串，少了显示输入的内容，适用于口令输入。
  	(该函数已被废弃，多线程不安全，可使用termios(3)的ECHO选项设置)
  */
  char *getpass( const char *prompt);
  ```

  ##### demo：实现用户登录密码校验：

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <unistd.h>
  #include <string.h>
  #include <shadow.h>
  #include <termios.h>
  
  //加密算法
  
  struct spwd* Getspnam(const char* name){
          struct spwd * spw;
          if(!(spw = getspnam(name))){
                  perror("getspnam() error");
                  exit(1);
          }
          return spw;
  }
  
  char * Getpass(const char*prompt){
          char * pwd;
          if(!(pwd = getpass(prompt))){
                  perror("getpass() error");
                  exit(1);
          }
          return pwd;
  }
  
  char* Crypt(const char* pwd,const char* salt){
          char * ret;
          if(!(ret = crypt(pwd,salt))){
                  perror("crypt() error");
                  exit(1);
          }
          return ret;
  }
  
  int main(int argc,char **argv){
          char *encode,*getpass_info;
          struct spwd *shadow_info;
          struct termios old,news;
          char pwd[512];
          if(argc < 2){
                  fprintf(stderr,"需要传入用户名\n");
                  exit(1);
          }
          //需要键入密码,下面是2种方法：
          //1、使用getpass(3)获取的字符串，就是后面的pwd
          //getpass_info = Getpass("Please enter your passwd: ");
  
          //2、使用termios选项
          fprintf(stdout,"Please enter your passwd : ");
          fflush(stdout);
          tcgetattr(STDIN_FILENO,&old); //获取当前输入流的终端属性
          memcpy(&news,&old,sizeof(news));
          news.c_lflag &= ~ECHO; //设置关闭回显功能选项
          news.c_lflag &= ~ECHONL;
          tcsetattr(STDIN_FILENO,TCSAFLUSH,&news); //关闭回显功能
  	    //获取阴影口令上下文
          fgets(pwd,sizeof(pwd),stdin);
          tcsetattr(STDIN_FILENO,TCSAFLUSH,&old);   //恢复现场 
          pwd[strlen(pwd) - 1] = 0;	//去掉输入的 \n
          fprintf(stdout,"\n");
          shadow_info = Getspnam(argv[1]); //通过参数用户名获取阴影口令文件的内容
          encode = Crypt(pwd,shadow_info->sp_pwdp); //加密，使用键入的口令 + 阴影口令，函数对阴影口令会自动截取前3个$的有效子串进行加密
          fprintf(stdout,"encode = %s\n",encode);
          fprintf(stdout,"shadow_encode = %s\n",shadow_info->sp_pwdp);
          fprintf(stdout,"match ? %d\n",strcmp(encode,shadow_info->sp_pwdp) == 0); //比较是否匹配
          return 0;
  }
  ```

  ###### 输出结果：注意获取阴影口令函数是需要root权限的。

  ```bash
   ./crypt tqx
   
  Please enter your passwd :	#关闭了回显功能，内容就不会显示
  密码是：tqx	#恢复回显功能后的输出
  encode = $6$tND/cQczrwpCPBb8$d0jB1/0CM9K86DMeDy/dNff8MDDHVImDqJ80bVXtT7hj5mxQ/5F1bzUArQGLpNYvyrhB8Sp9TvunTBeqRZUik/
  shadow_encode = $6$tND/cQczrwpCPBb8$d0jB1/0CM9K86DMeDy/dNff8MDDHVImDqJ80bVXtT7hj5mxQ/5F1bzUArQGLpNYvyrhB8Sp9TvunTBeqRZUik/
  match ? 1
  ```

  

- #### 解析命令行参数，获取相关形式的时间：

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <unistd.h>
  #include <string.h>
  #include <time.h>
  #define FMT_BUFSIZ 512
  #define TIME_BUF_SIZ 512
  #define         SWITCH_OPT(num,str)     case num :                                       \
                                                  strncat(fmtbuf,str,remain_size);                         \
                                                  remain_size = FMT_BUFSIZ - strlen(fmtbuf);\
                                          break
  //使用命令行参数解析函数getopt(3)
  //以解析当前时间为例，根据不同的选项输入，返回选项所代表的时间值
  /**
   *      Y：年
   *      m：月
   *      d：日
   *      H：小时
   *      M：分钟
   *      S：秒
   */
  int main(int argc,char ** argv){
          //1、getopt(3)函数解析命令选项，生成fmt字符出
          int optval;
          char fmtbuf[FMT_BUFSIZ],time_buf[TIME_BUF_SIZ];
          size_t remain_size;
          time_t ctime;
          struct tm *tmp;
          remain_size = FMT_BUFSIZ;
      	//getopt(3)解析短命令，拼接格式化字符串
          while((optval = getopt(argc,argv,"YmdHMS")) > 0){
                  switch(optval){
                          SWITCH_OPT('Y',"%Y ");
                          SWITCH_OPT('m',"%m ");
                          SWITCH_OPT('d',"%d ");
                          SWITCH_OPT('H',"%H ");
                          SWITCH_OPT('M',"%M ");
                          SWITCH_OPT('S',"%S ");
                          default:
                                  break;
                  }
          }
  
          //2、根据fmt使用strftime(3)解析当前的时间，输出
          ctime = time(NULL);
          tmp = localtime(&ctime);
          strftime(time_buf,sizeof(time_buf),fmtbuf,tmp);
          puts(time_buf);
          exit(0);
  }
  ```

  

- #### 实现指令：`ls`功能，目前支持的选项有：`-a -l -i -n`

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <sys/stat.h>
  #include <unistd.h>
  #include <fcntl.h>
  #include <string.h>
  #include <sys/types.h>
  #include <pwd.h>
  #include <grp.h>
  #include <glob.h>
  #include <time.h>
  /***********要查询的文件名最大数量****************/
  #define REQUEST_PATH_SIZE 128
  
  /***********权限与时间字符串缓冲区的最小大小****************/
  #define MODE_BUF_SZ_MIN 16
  #define TIME_BUF_SZ_MIN 128
  
  /***********权限与时间字符串缓冲区的当前大小****************/
  #define MODE_BUF_SIZ 16
  #define TIME_BUF_SIZ 128
  
  /*********定义展示哪些字段的宏***************/
  
  //展示INODE号码
  #define SHOW_INODE 001
  //展示所有文件，包括隐藏文件
  #define SHOW_ALL 002
  //以列表形式展示，展示用户名与组名
  #define SHOW_LIST 004
  //列表展示，展示用户ID+GID
  #define SHOW_IDS 010
  
  typedef unsigned long int show_flg_t;//选项的类型
  
  //宏函数，用于清空标志位
  #define show_flag_clear(flg_name) flg_name = 0L
  
  //switch() 中的case语句
  #define MODE_CASE(type,val)     case type :             \
                                          ret = val;      \
                                  break
  
  //实现ls功能，附加选项有-a -l -n -i
  // -i :显示inode号码.
  // -a:显示所有文件名，包括隐藏文件
  // -l:列表形式显示，显示文件所属+组名
  // -n：列表形式显示，显示文件属主ID+组ID
  
  //解析命令行参数
  void parse_arguments(int argc,char * const * argv,const char *optstr,\
                                    char **filepath,int *filepath_sizep,show_flg_t *show_flags);
  //格式化时间，放入缓冲区
  void format_time(char *time_buf,size_t bufsize,time_t t);
  //格式化权限字符串，放入缓冲区
  void config_mode(char *mode_buf,size_t modesize,mode_t mode);
  //打印文件相关的内容
  void print_file(int flags,struct stat *st,const char *filepath);
  
  /***********包裹函数***************/
  int Lstat(const char *path, struct stat *buf);
  struct passwd *Getpwuid(uid_t uid);
  struct group *Getgrgid(gid_t gid);
  int Chdir(const char *path);
  char *Getcwd(char *buf,size_t sz);
  int Glob(const char *pattern, int flags,
                                  int (*errfunc) (const char *epath, int eerrno),
                                                  glob_t *pglob);
  
  //实现自定义的功能myls ，可使用的选项：-l -n -i -a
  int main(int argc,char **argv){
          int i;
          char *filepath[REQUEST_PATH_SIZE];//解析命令行得到的文件名数组
          int filepath_size; //文件名个数
          show_flg_t flags;	//选项位图
          static struct stat st;
          glob_t glb;
          size_t j;
          char *lineptr;//字符 / 在路径中最后出现的偏移量，作用于截取文件名
          char *current_dirp; //记录当前目录
          if(TIME_BUF_SIZ < TIME_BUF_SZ_MIN){
                  fprintf(stderr,"Invalid sizeof(time_buf)! \n");
                  exit(1);
          }
  
          if(MODE_BUF_SIZ < MODE_BUF_SZ_MIN){
                  fprintf(stderr,"Invalid sizeof(mode_buf)! \n");
                  exit(1);
          }
      
          //记录当前工作目录
          current_dirp = Getcwd(NULL,0);
  		
      	//清空选项标志位，解析命令行参数
          show_flag_clear(flags);
          parse_arguments(argc,argv,"-lina",filepath,&filepath_size,&flags);
  
          //开始遍历文件路径的数组，逐个调用lstat(2)函数，获取它们的属性
          for(i = 0;i < filepath_size;++i){
                  Lstat(filepath[i],&st);
  
                  fprintf(stdout,"%s: \n",filepath[i]);
  
                  //如果是目录，打开目录获取下方值
                  if(S_ISDIR(st.st_mode)){
                          //改变工作目录到这个文件夹
                          Chdir(filepath[i]);
                      	//使用glob(3)获取该文件夹下的所有非文件
                          Glob("*",0,NULL,&glb);
                      
                          //如果需要展示所有文件，那就追加隐藏文件
                          if(flags & SHOW_ALL)
                                  Glob(".*",GLOB_APPEND,NULL,&glb);
                      
                          //遍历所有文件名，获取它们的属性
                          for(j = 0;j < glb.gl_pathc;++j){
                                  Lstat(glb.gl_pathv[j],&st);
                                  print_file(flags,&st,glb.gl_pathv[j]);
                          }
                      
                          globfree(&glb);
  
                          //恢复工作目录
                          Chdir(current_dirp);
                  }
                  else{
                          //如果是文件，直接调用下方
                          //按照 /截取文件名用于输出
                          lineptr = strrchr(filepath[i],'/');
                          if(lineptr) //存在 /,展示后面的文件名
                                  print_file(flags,&st,lineptr + 1);
                          else	//不存在 /,展示这个文件名
                                  print_file(flags,&st,filepath[i]);
                  }
                  fprintf(stdout,"\n");
          }
          fprintf(stdout,"\n");
          exit(0);
  }
  
  int Chdir(const char *path){
          int ret;
          if((ret = chdir(path)) < 0){
                  perror("chdir() error");
                  exit(1);
          }
          return ret;
  }
  
  char *Getcwd(char *buf,size_t sz){
          char *ptr;
          if(!(ptr = getcwd(buf,sz))){
                  perror("getcwd() error");
                  exit(1);
          }
          return ptr;
  }
  
  int Glob(const char *pattern, int flags,
                                  int (*errfunc) (const char *epath, int eerrno),
                                          glob_t *pglob){
          int ret;
          if(ret = glob(pattern,flags,errfunc,pglob))
                  perror("glob() error");
          return ret;
  }
  
  void print_file(int flags,struct stat *st,const char *filepath){
          struct passwd *pwd;
          struct group *grp;
          char time_buf[TIME_BUF_SIZ];
          char mode_buf[MODE_BUF_SIZ];
          //拼接属性值
          //1、是否获取INODE
          if(flags & SHOW_INODE)
                  fprintf(stdout,"%8lu ",st->st_ino);
          if(flags & SHOW_LIST){
                  //2、拼接权限
                  memset(mode_buf,0,sizeof(mode_buf));
                  config_mode(mode_buf,sizeof(mode_buf),st->st_mode);
                  fprintf(stdout,"%s ",mode_buf);
  
                  //展示链接数
                  fprintf(stdout,"%2lu ",st->st_nlink);
  
                  //有n选项就显示用户ID与组ID，否则显示用户名与组名
                  if(flags & SHOW_IDS)
                          fprintf(stdout,"%4lu %4lu ",st->st_uid,st->st_gid);
                  else{  //显示用户名与组名
                          pwd = Getpwuid(st->st_uid);
                          grp = Getgrgid(st->st_gid);
                          fprintf(stdout,"%s %s ",pwd->pw_name,grp->gr_name);
                  }
  
                  //写入大小
                  fprintf(stdout,"%5lu ",st->st_size);
  
                  //写入时间：这里是最后一次修改时间，以 月份 日 时:分形式
                  format_time(time_buf,sizeof(time_buf),st->st_mtime);
                  fprintf(stdout,"%s ",time_buf);
                  //最后加入文件名，并添加换行
                  fprintf(stdout,"%s\n",filepath);
          }else
                  //最后加入文件名，并添加换行
                  fprintf(stdout,"%s ",filepath);
  }
  
  struct tm *Localtime(const time_t *timep){
          struct tm *tim;
          if((tim = localtime(timep)) == NULL){
                  perror("localtime() error");
                  exit(1);
          }
          return tim;
  }
  
  size_t Strftime(char *s, size_t max, const char *fmt,const struct tm *tm){
          size_t sz;
          if((sz = strftime(s,max,fmt,tm)) == 0){
                  perror("strftime() error");
                  exit(1);
          }
          return sz;
  }
  //辨别文件类型
  int config_file_type(mode_t mode){
          int ret;
          switch(mode & S_IFMT){
                  MODE_CASE(S_IFREG,'-');
                  MODE_CASE(S_IFDIR,'d');
                  MODE_CASE(S_IFCHR,'c');
                  MODE_CASE(S_IFBLK,'b');
                  MODE_CASE(S_IFIFO,'p');
                  MODE_CASE(S_IFSOCK,'s');
                  MODE_CASE(S_IFLNK,'l');
                  default :
                          fprintf(stderr,"参数出错，进程退出!\n");
                          _exit(1);
                  break;
          }
          return ret;
  }
  /**********************拼接权限字符串的宏************************************/
  #define MODE_PERMISSION(type,val1,val2,index)   if(mode & (type))       \
                                                   mode_buf[index] = val1;\
                                                  else                    \
                                                   mode_buf[index] = val2
  
  #define MODE_PERMISSION_SID(type1,type2,val1,val2,val3,index)  if((mode & (type1)) == 0)\
                                                          mode_buf[index] =  val3;        \
                                                     else if(mode & (type2))              \
                                                          mode_buf[index] = val2;         \
                                                     else                                 \
                                                          mode_buf[index] = val1
  
  void config_mode(char *mode_buf,size_t modesize,mode_t mode){
          mode_buf[0] = config_file_type(mode);
          //当前用户权限
          MODE_PERMISSION(S_IRUSR,'r','-',1);
          MODE_PERMISSION(S_IWUSR,'w','-',2);
          MODE_PERMISSION_SID(S_IXUSR,S_ISUID,'x','s','-',3);
  
          //组
          MODE_PERMISSION(S_IRGRP,'r','-',4);
          MODE_PERMISSION(S_IWGRP,'w','-',5);
          MODE_PERMISSION_SID(S_IXGRP,S_ISGID,'x','s','-',6);
  
          //其他
          MODE_PERMISSION(S_IROTH,'r','-',7);
          MODE_PERMISSION(S_IWOTH,'w','-',8);
          MODE_PERMISSION(S_IXOTH,'x','-',9);
  
          //粘着位
          MODE_PERMISSION(S_ISVTX,'t',mode_buf[9],9);
          mode_buf[10] = '.';
  }
  
  void format_time(char *time_buf,size_t bufsize,time_t t){
          struct tm *tmp;
          tmp = Localtime(&t);
          Strftime(time_buf,bufsize,"%b %e %H:%M",tmp);
  }
  
  struct group *Getgrgid(gid_t gid){
          struct group* grp;
          if(!(grp = getgrgid(gid))){
                  perror("getgrgid() error");
                  exit(1);
          }
          return grp;
  }
  
  struct passwd *Getpwuid(uid_t uid){
          struct passwd *pwd;
          if(!(pwd = getpwuid(uid))){
                  perror("getpwuid() error");
                  exit(1);
          }
          return pwd;
  }
  
  int Lstat(const char *path, struct stat *buf){
          int ret;
          if((ret = lstat(path,buf)) < 0){
                  perror("lstat() error");
                  exit(1);
          }
          return ret;
  }
  
  void parse_arguments(int argc,char * const * argv,const char *optstr,\
                  char **filepath,int *filepath_sizep,show_flg_t *show_flags){
          int size = 0;
          int optval;
          while((optval = getopt(argc,argv,optstr)) > 0){//getopt(3)解析选项，存在的将选项位置1
                  switch(optval){
                          case 'l':
                                  *show_flags |= SHOW_LIST;
                                  break;
                          case 'i':
                                  *show_flags |= SHOW_INODE;
                                  break;
                          case 'n':
                                  *show_flags |= SHOW_IDS | SHOW_LIST;
                                  break;
                          case 'a':
                                  *show_flags |= SHOW_ALL;
                                  break;
                          case 1 : //文件名，将其放入数组
                                  filepath[size++] = argv[optind - 1];
                                  break;
                          default :
                                  fprintf(stderr,"occur error..\n");
                                  _exit(1);
                                  break;
                  }
          }
          //如果没有声明查询的文件名，将当前目录写入
          if(!size)
                  filepath[size++] = ".";
          *filepath_sizep = size;
          return;
  }
  ```

  输出结果：

  ```bash
  $ ./a.out -lni  ..  .	#展示上级目录 & 当前目录的文件列表
  ..:
   1528772 drwxrwxrwx.  3 1000 1000   132 Nov  7 12:29 page3
  55591093 drwxrwxrwx.  3 1000 1000   268 Nov  9 21:32 page4
  55573487 drwxrwxrwx.  3 1000 1000   140 Nov  7 12:29 page5
  19018418 drwxrwxrwx.  2 1000 1000   226 Nov  8 17:48 page6
  35382892 drwxrwxrwx.  2 1000 1000   110 Nov  7 12:29 page7
  52505446 drwxrwxrwx.  2 1000 1000   134 Nov  7 12:29 practise
  
  .:
  55588412 -rw-rw-r--.  1 1000 1000    32 Nov  7 12:29 Makefile
  55591076 -rwxrwxr-x.  1 1000 1000 20176 Nov  9 21:32 a.out
  55591094 -rw-rw-r--.  1 1000 1000   624 Nov  7 12:29 bigfile.c
  55591102 -rw-rw-r--.  1 1000 1000   418 Nov  7 12:29 flen_stat.c
  55591103 -rw-rw-r--.  1 1000 1000   854 Nov  7 12:29 ftype-lstat.c
  55573484 -rw-rw-r--.  1 1000 1000   853 Nov  7 12:29 ftype.c
  55573485 -rw-rw-r--.  1 1000 1000  1052 Nov  7 12:29 glob.c
   1528787 drwxrwxrwx.  3 1000 1000   132 Nov  7 12:29 lnk
  55588413 -rw-rw-r--.  1 1000 1000  2954 Nov  7 12:29 mydu.c
  55591075 -rwxrwxr-x.  1 1000 1000 13880 Nov  9 20:20 myls
  55591078 -rw-rw-r--.  1 1000 1000  8251 Nov  9 21:32 myls.c
  55588415 -rw-rw-r--.  1 1000 1000   177 Nov  7 12:29 open_rwx.c
  55588414 -rw-rw-r--.  1 1000 1000  1014 Nov  7 12:29 opendir.c
  55588416 -rw-rw-r--.  1 1000 1000   102 Nov  7 12:29 pattern.c
  55588417 -rw-rw-r--.  1 1000 1000   348 Nov  7 12:29 suid.c
  55588418 -rw-rw-r--.  1 1000 1000   197 Nov  7 12:29 trunc.c
  55588419 -rw-rw-r--.  1 1000 1000   263 Nov  7 12:29 umask.c
  ```

  

- ####  解释器与解释文件：

  ###### 解释文件：可执行的文本文件，首行格式为：

  ```bash
  #! pathname [optional-argument]	
  ```

  如通常写的`shell`脚本以：

  ```bash
  #! /bin/bash
  ```

  这个文件就是解释文件。

  ###### 解释器：解释文件第一行中的`pathname`，就是解释器。通俗来说就是内核调用`exec(3)`函数时所指定的程序路径，后面当然可以带参数。

  在执行解释文件时，`shell`进程会打开文件，读取文件中的解释器路径，`fork(2)`子进程，子进程调用`exec()`函数执行解释器，连同参数一并传入。这就是解释文件的工作过程。

  demo：现有一个打印文件类型的源文件`ftype.c`：

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <sys/stat.h>
  #include <sys/types.h>
  #include <unistd.h>
  //给一个文件名，返回它的文件类型
  #define FILE_TYPE(__COMPARED,__RESVAL) case __COMPARED : \
                                          res = __RESVAL; \
                                          break
  static int ftype(const char *fname);
  
  int main(int argc,char **argv){
  
          if(argc < 2)
          {
                  fprintf(stderr,"Usage main() : param invalid !\n");
                  exit(EXIT_FAILURE);
          }
  
          fprintf(stdout,"文件类型 : %c\n",ftype(argv[1]));
          return 0;
  }
  
  static int ftype(const char *fname){
          struct stat st;
          int res;
          if(stat(fname,&st) < 0){
                  perror("stat() error");
                  exit(EXIT_FAILURE);
          }
  
          switch(st.st_mode & S_IFMT){
                  FILE_TYPE(S_IFLNK,'l');
                  FILE_TYPE(S_IFREG,'r');
                  FILE_TYPE(S_IFDIR,'d');
                  FILE_TYPE(S_IFCHR,'c');
                  FILE_TYPE(S_IFBLK,'b');
                  FILE_TYPE(S_IFSOCK,'s');
                  FILE_TYPE(S_IFIFO,'p');
                  default :
                          res = 'u';
                          break;
          }
          return res;
  }
  ```

  需要传入文件名作为参数，编译后可执行文件为`ftype`.

  新建解释文件 `interpreter.sh`：

  ```bash
  #! /home/tqx/linux-learn/APUE/page4/ftype ftype.c
  ```

  写入的解释器为可执行程序`ftype`的绝对路径 ，并携带参数为要查询的文件名。

  执行`.sh`文件：

  ```bash
  $ ./interpreter.sh
  
  文件类型 : r
  ```

  

- #### 实现自定义`shell`功能 `myshell.c`：

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <unistd.h>
  #include <sys/wait.h>
  #include <string.h>
  #include <glob.h>
  //命令行截取的字符序列，用于strtok(3)按照该字符序列截取每个子串
  #define CMD_LINE_SPLIT " \t\n"
  #define EXIT_FIAG "exit"
  #define LOGOUT_FLAG "logout"
  /*******自定义myshell*********/
  
  //自定义命令行的结构体，便于扩展
  typedef struct {
      glob_t globres;
  } cmd_t ;
  
  /*输出提示符*/
  static void prompt(){
      fprintf(stdout,"my-shell01$ ");
      fflush(stdout);
  }
  
  //解析输入的字符串，将其转化成argv风格的数组
  static void parse_cmd(char *cmdp,cmd_t * cmd){
      char *saveptr,*token;
      char *lineptr = NULL;
      size_t lsz = 0;
      unsigned int i = 0;
      while(1){
          token = strtok_r(cmdp,CMD_LINE_SPLIT,&saveptr);//使用strtok(3)按照字符截取每个参数
          if(!token)
              break;
          //解析这个字符串
          //使用glob函数的GLOB_NOCHECK选项将字符串放入到字符串数组
          if(glob(token,GLOB_NOCHECK | GLOB_APPEND * i ,NULL,&cmd->globres) < 0){
              perror("glob()");
              exit(1);
          }
          i = 1;
          cmdp = NULL;
      }
      return;
  }
  
  int main(int argc,char **argv){
      pid_t pid;
      static cmd_t cmd;
      char *lineptr = NULL;
      size_t lsz = 0,exit_len,out_len;
      exit_len = strlen(EXIT_FIAG);
      out_len = strlen(LOGOUT_FLAG);
      while(1){
          /****输入提示符********/
          prompt();
          if(getline(&lineptr,&lsz,stdin) < 0){
              perror("getline() error");
              exit(1);
          }
          //添加退出判断语句
          if(strncasecmp(lineptr,EXIT_FIAG,exit_len) == 0 \
                  || strncasecmp(lineptr,LOGOUT_FLAG,out_len) == 0 \
                  || strncasecmp(lineptr,"q",1) == 0)
              break;
          /**解析字符串，以空格为分隔符，第一个参数必定是要可执行文件路径**/
          parse_cmd(lineptr,&cmd);
          if(0) //内部命令
          {
          }else //外部命令
          {
              //创建进程
              if((pid = fork()) < 0){
                  perror("fork()");
                  exit(1);
              }
              if(pid == 0){
                  execvp(cmd.globres.gl_pathv[0],cmd.globres.gl_pathv);
                  perror("exec()");
                  exit(1);
              }
              waitpid(-1,NULL,0);
          }
          globfree(&cmd.globres);
      }
      if(lineptr)
          free(lineptr);
      exit(0);
  }
  ```

  

- #### 获取/设置进程组ID:

  ##### 描述

  > Linux 提供以下全部接口，用于获取、设置进程的进程组 `ID（PGID）`。
  >
  > **`POSIX.1` 标准推荐优先使用：`getpgrp(void)` 获取调用进程的 `PGID`；`setpgid()` 修改进程的 `PGID`。**

  > `setpgid()` 将 `pid` 指定进程的 `PGID` 设置为 `pgid`。若 `pid` 为 0，则指代调用进程自身；若 `pgid` 为 0，则将该进程的 PGID 设置等于它自己的 PID。如果用 `setpgid()` 将一个进程移入另一个进程组（部分 Shell 创建管道时就是这么做的），**两个进程组必须属于同一个会话**（参见 `setsid(2)`、`credentials(7)`）。这种场景下，`pgid` 代表一个已存在、将要加入的进程组，并且该进程组的会话 ID，必须和待加入进程的会话 ID 一致。

  > `POSIX.1` 版本无参 `getpgrp()`：返回调用进程自身的 `PGID`。

  > `getpgid()`：返回 `pid` 指定进程的 `PGID`；`pid` 为 0 时代表调用进程。（很少需要读取其他进程的 `PGID`；读取自身优先用 `POSIX` 的 `getpgrp()`）

  > System V 风格无参 `setpgrp()`：等价于 `setpgid(0, 0)`。

  > BSD 带参数版本 `setpgrp(pid, pgid)`：等价于 `setpgid(pid, pgid)`。

  > BSD 单参 `getpgrp(pid)`：等价于 `getpgid(pid)`。

  ##### 返回值

  > `setpgid()`、`setpgrp()`：成功返回 0；失败返回 -1，并设置 `errno`。

  > `POSIX` 无参 `getpgrp()`：永远返回调用者的进程组 ID，不会失败。

  > `getpgid()`、BSD 带参 `getpgrp()`：成功返回进程组 ID；失败返回 -1，并设置 `errno`。

  ```c
  #include <unistd.h>
  
  int setpgid(pid_t pid, pid_t pgid);
  pid_t getpgid(pid_t pid);
  
  pid_t getpgrp(void);                 /* POSIX.1 version */
  pid_t getpgrp(pid_t pid);            /* BSD version */
  
  int setpgrp(void);                   /* System V version */
  int setpgrp(pid_t pid, pid_t pgid);  /* BSD version */
  ```

  demo 1:

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <unistd.h>
  #include <sys/wait.h>
  //获取进程组的ID
  int main(){
      pid_t pid,cid;
      pid = getpgrp();
      if(fork() == 0){
          fprintf(stdout,"子进程pgid = %llu\n",pid);
          fprintf(stdout,"子进程pgid1 = %llu\n",getpgid(0));
          fprintf(stdout,"子进程pid = %llu\n",getpid());
          exit(0);
      }
      if((cid = waitpid(-1,NULL,0)) > 0)
          fprintf(stdout,"子进程ID = %llu\n",cid);
      fprintf(stdout,"pgid = %llu\n",pid);
      fprintf(stdout,"pgid1 = %llu\n",getpgid(0));
      fprintf(stdout,"pid = %llu\n",getpid());
      exit(0);
  }
  ```

  demo 2:

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <unistd.h>
  #include <sys/wait.h>
  //设置进程组的ID
  int main(){
      pid_t cid;
      if(fork() == 0){
          //修改子进程自己的组ID
          setpgid(0,0);
          fprintf(stdout,"子进程pgid1 = %llu\n",getpgid(0));
          fprintf(stdout,"子进程pid = %llu\n",getpid());
          sleep(5);
          exit(0);
      }
      if((cid = waitpid(-1,NULL,0)) > 0)
          fprintf(stdout,"子进程ID = %llu\n",cid);
      fprintf(stdout,"pgid1 = %llu\n",getpgid(0));
      fprintf(stdout,"pid = %llu\n",getpid());
      exit(0);
  }
  ```

  

- #### 创建守护进程：

  ```c
  #include <stdio.h>
  #include <stdlib.h>
  #include <unistd.h>
  #include <sys/stat.h>
  #include <sys/types.h>
  #include <signal.h>
  #include <fcntl.h>
  #define RETARGET_FILE_NAME "/dev/null"
  //创建守护进程
  //1、fork()子进程，父进程退出
  //2、子进程设置文件创建掩码umask，这一步是为了守护进程需要创建文件时所使用
  //3、通过setsid(3)创建新的会话,这一项所做的有：创建新会话、自己成为新会话的leader、脱离与之前控制终端的联系
  //4、彻底屏蔽SIGHUP信号，方法是使用sigaction将SIGHUP信号设置为忽略处理
  //5、fork()子进程，父进程退出，这一步是解决父进程仍然是会话leader的问题，
  //如果后面该进程再次打开一个终端，那就可以通过终端对其发送信号，违背了守护进程初衷，再次生成的子进程不是leader
  //子进程作为一个孤儿进程组，无法再次获得控制终端，再进行设置。
  //6、改变进程工作目录，这样做避免进程挂载到的目录无法卸载。
  //7、关闭文件描述符0、1、2.严谨一点的，关闭所有文件描述符表的fd，具体描述符表大小通过sysconf(3)获取
  //或者将0、1、2描述符重定向到/dev/null
  int main(){
      pid_t pid;
      int fd;
      umask(0);//设置文件掩码
  
      if((pid = fork()) < 0){
          perror("fork()");
          exit(1);
      }else if(pid > 0) //父进程退出
          exit(0);
  
      //子进程创建新会话
      if(setsid() == ((pid_t) -1)){
          perror("setsid()");
          exit(1);
      }
  
      //忽略SIGHUP信号
      struct sigaction sa;
      sa.sa_handler = SIG_IGN;
      sa.sa_flags = 0;
      sigemptyset(&sa.sa_mask);
      if(sigaction(SIGHUP,&sa,NULL) < 0){
          perror("sigaction()");
          exit(1);
      }
  
      //再次创建子进程，使其不再成为会话的首领
      if((pid = fork()) < 0){
          perror("fork()");
          exit(1);
      }else if(pid > 0)
          exit(0);
  
      if(chdir("/") < 0){//改变工作目录到根目录
          perror("chdir()");
          exit(1);
      }
  
      //重定向文件描述符0、1、2
      fd = open(RETARGET_FILE_NAME,O_RDWR);
      if(fd < 0){
          perror("open()");
          exit(1);
      }
  
      dup2(fd,STDIN_FILENO);
      dup2(fd,STDOUT_FILENO);
      dup2(fd,STDERR_FILENO);
      if(fd != STDIN_FILENO && fd != STDOUT_FILENO && fd != STDERR_FILENO)
  	    close(fd);
  
      while(1)
          pause();
  }
  ```

  

- #### 系统日志`syslog(3)`：

  ```c
  #include <syslog.h>
  void openlog(const char *ident, int option, int facility);
  void syslog(int priority, const char *format, ...);
  void closelog(void);
  
  #include <stdarg.h>
  void vsyslog(int priority, const char *format, va_list ap);
  ```

  > `openlog()` 为程序建立一条到系统日志服务的连接。`ident` 指向的字符串会被加到每一条日志消息头部，通常设为程序名。如果 `ident` 为 `NULL`，则默认使用程序名。（`POSIX.1-2008` 标准并未规定 `ident` 为 `NULL` 时的行为，属于 Linux 扩展）.
  >
  > 参数 `option` 是标志位，控制 `openlog()` 以及后续 `syslog()` 的行为。`facility` 设置一个默认日志设施类别：后续调用 `syslog()` 如果没有单独指定设施，就用这个默认值。`option` 和 `facility` 的可选取值见下文。 `openlog()` 本身是可选的；如果需要，`syslog()` 内部会自动调用它，这种情况下 `ident` 默认是 `NULL`。
  >
  > `syslog()` 生成一条日志消息，由 `syslogd`（系统日志守护进程）分发处理。 `priority`（优先级）由 **设施 (facility) | 日志级别 (level)** 按位或组合而成（后面说明）。 后面参数和 `printf` 类似：格式化字符串 + 可变参数。有一个特殊占位符：`%m`，它会自动替换成 `strerror(errno)` 对应的错误描述文本。日志接口会按需自动追加末尾换行符，不需要你手动加 `\n`。
  >
  > `vsyslog()` 的功能和 `syslog()` 完全一致；区别在于它接收的是已经通过 `stdarg` 可变参数宏解析好的 `va_list`，适合封装日志函数时使用。

  ##### 一、option —— `openlog()` 的 `option` 参数（可用 `|` 按位或组合）

  表格

  | 常量         | 含义（中文翻译）                                             | 备注                                 |
  | ------------ | ------------------------------------------------------------ | ------------------------------------ |
  | `LOG_CONS`   | 向系统日志发送出错时，直接把消息写入系统控制台               | 兜底输出通道                         |
  | `LOG_NDELAY` | 立即建立连接（通常是在记录第一条消息时才建立连接）           | 立即打开 `/dev/log`                  |
  | `LOG_NOWAIT` | 记录消息时不等待可能创建的 子进程                            | glibc 不创建 子进程，Linux 上无效    |
  | `LOG_ODELAY` | 与 `LOG_NDELAY` 相反，连接延迟到首次调用 `syslog()` 时才建立 | **默认值**，无需显式指定             |
  | `LOG_PERROR` | 同时把消息打印到 `stderr`                                    | 非 POSIX（POSIX.1-2001/2008 未包含） |
  | `LOG_PID`    | 每条消息附加记录进程 PID                                     | 常用于多进程服务区分来源             |

  ##### 二、facility —— 消息来源类型（设施）

  表格

  | 常量                        | 含义                               | 说明                     |
  | --------------------------- | ---------------------------------- | ------------------------ |
  | `LOG_AUTH`                  | 安全 / 认证相关消息                | 登录、su 等              |
  | `LOG_AUTHPRIV`              | 安全 / 认证相关消息（私有）        | 仅授权用户可读           |
  | `LOG_CRON`                  | 时钟守护进程（`cron` 与 `at`）     | 定时任务                 |
  | `LOG_DAEMON`                | 没有单独 facility 值的系统守护进程 | 通用后台服务             |
  | `LOG_FTP`                   | ftp 守护进程                       | —                        |
  | `LOG_KERN`                  | 内核消息                           | **不能由用户态进程产生** |
  | `LOG_LOCAL0` ~ `LOG_LOCAL7` | 保留给本地自定义使用               | 共 8 个，配置最灵活      |
  | `LOG_LPR`                   | 行式打印机子系统                   | —                        |
  | `LOG_MAIL`                  | 邮件子系统                         | —                        |
  | `LOG_NEWS`                  | USENET 新闻子系统                  | —                        |
  | `LOG_SYSLOG`                | `syslogd(8)` 自身内部产生的消息    | 日志系统自己             |
  | `LOG_USER`                  | 通用用户态消息                     | **默认值**               |
  | `LOG_UUCP`                  | UUCP 子系统                        | —                        |

  > facility 的意义：让 `syslog.conf` / `rsyslog.conf` 能按不同来源分别配置处理策略（不同文件、不同转发、不同丢弃规则）。

  ##### 三、level —— 消息重要性（按重要性从高到低）

  表格

  | 序号 | 常量          | 含义             | 典型场景                   |
  | ---- | ------------- | ---------------- | -------------------------- |
  | 0    | `LOG_EMERG`   | 系统已不可用     | 严重宕机、panic            |
  | 1    | `LOG_ALERT`   | 必须立即采取行动 | 磁盘即将写满、数据库不可用 |
  | 2    | `LOG_CRIT`    | 临界状况         | 关键硬件故障               |
  | 3    | `LOG_ERR`     | 错误状况         | 调用失败、资源申请失败     |
  | 4    | `LOG_WARNING` | 警告状况         | 可恢复异常、参数异常       |
  | 5    | `LOG_NOTICE`  | 正常但重要的情况 | 配置重载、服务启停         |
  | 6    | `LOG_INFO`    | 提示性信息       | 常规流程记录               |
  | 7    | `LOG_DEBUG`   | 调试级消息       | 开发 / 排障期临时打开      |

  > 数值越小，优先级越高。`priority = facility | level`。

  ##### 四、配套：`setlogmask(3)` 级别过滤

  表格

  | 宏 / 函数                        | 作用                                                         |
  | -------------------------------- | ------------------------------------------------------------ |
  | `setlogmask(mask)`               | 设置日志掩码，只有掩码中置位的级别会被真正输出               |
  | `LOG_MASK(pri)`                  | 生成 “只包含某单一级别” 的掩码位                             |
  | `LOG_UPTO(pri)`                  | 生成 “从 `LOG_EMERG` 到 `pri`（含）” 的掩码，屏蔽更低优先级之外的？准确说法：屏蔽比 `pri` 更低重要性的级别 |
  | `setlogmask(LOG_UPTO(LOG_INFO))` | 只输出 `EMERG`~`INFO`，`LOG_DEBUG` 被丢弃（常见生产配置）    |

  demo:

  ```c
  #include <syslog.h>
  #include <stdio.h>
  #include <unistd.h>
  #include <fcntl.h>
  #define PRO_NAME "mysyslog"
  //syslog()的使用
  int main(){
      //1、直接使用syslog(3)
      /*
         if(open("./name12.txt",O_RDONLY)){
         syslog(LOG_ERR | LOG_USER,"open file \"./name12.txt\" error : %m");
         return -1;
         }
         */
  
      //2、使用openlog(3)，给日志输出进行适当配置
      /*
         openlog(PRO_NAME,LOG_PID | LOG_CONS,LOG_USER);
         if(open("./name12.txt",O_RDONLY)){
         syslog(LOG_ERR | LOG_USER,"open file \"./name12.txt\" error : %m");
         return -1;
         }
         */
  
      //3、设置了日志掩码
      openlog(PRO_NAME,LOG_PID | LOG_CONS,LOG_USER);
      int oldmask = setlogmask(LOG_UPTO(LOG_ERR));
      printf("原掩码 = %d\n",oldmask);
      if(open("./name12.txt",O_RDONLY)){
          syslog(LOG_ERR | LOG_USER,"open file \"./name12.txt\" [level: LOG_ERR] : %m");
          syslog(LOG_WARNING | LOG_USER,"open file \"./name12.txt\" [level: LOG_WARNING] : %m");
          return -1;
      }
      return 0;
  }
  ```

  

- #### 初始化加载,且在进程生命周期内仅执行一次:

  ```c
  #include <pthread.h>
  
  int pthread_once(pthread_once_t *once_control,
        void (*init_routine)(void));
  pthread_once_t once_control = PTHREAD_ONCE_INIT;
  ```

  进程内任意线程第一次以同一个 `once_control` 调用 `pthread_once()` 时，会无参执行 `init_routine`。后续使用同一个 `once_control` 调用 `pthread_once()`，不会再执行初始化函数。

  当 `pthread_once()` 返回时，`init_routine` 一定已经执行完成。`once_control` 变量用来标记对应的初始化例程是否已经执行过。

  `pthread_once()` **本身不是取消点**。但是，如果 `init_routine` 内部是取消点、并且该线程在 `init_routine` 中被取消，则 `once_control` 的状态表现如同 `pthread_once()` 从未被调用过。

  宏常量 `PTHREAD_ONCE_INIT` 在头文件 `<pthread.h>` 中定义。

  如果 `once_control` 是**自动存储期（栈变量）**，或者没有用 `PTHREAD_ONCE_INIT` 初始化，`pthread_once()` 的行为是未定义的。

  ###### demo:

  以下初始化一次的函数：

  ```c
  static int random_is_initialized = 0;
  extern int initialize_random();
  
  int random_function()
  {
    if (random_is_initialized == 0) {
        initialize_random();
        random_is_initialized = 1;
    }
    ... /* Operations performed after initialization. */
  }
  ```

  可以使用`pthread_once(3)`:

  ```c
  #include <pthread.h>
  static pthread_once_t random_is_initialized = PTHREAD_ONCE_INIT;
  extern int initialize_random();
  
  int random_function()
  {
    (void) pthread_once(&random_is_initialized, initialize_random);
    ... /* Operations performed after initialization. */
  }
  ```

  

- 