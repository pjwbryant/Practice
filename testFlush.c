#include <stdio.h>
#include <unistd.h>

void test(){

    printf("test\r"); //回车回到当前行首
    // fflush(stdout);
    sleep(2);
    printf("test\n");
}


void test1(){
    printf("=== 有 fflush: 进度条实时更新 ===\n");
    for (int i = 0; i <= 20; i++) { //每个大循环都重新显示
        printf("\r["); //加\r回到行首覆盖之前的内容
        for (int j = 0; j < 20; j++) printf(j < i ? "#" : " ");
        printf("] %3d%%", i * 5);
        fflush(stdout);   /* 立即刷新，终端马上看到 */
        usleep(100000);   /* 100ms */
    }
    printf("\n完成...\n\n");

    printf("=== 没有 fflush: 所有内容憋到最后一起输出 ===\n");
    for (int i = 0; i <= 20; i++) {
        printf("\r[");
        for (int j = 0; j < 20; j++) printf(j < i ? "#" : " ");
        printf("] %3d%%", i * 5);
        /* 没有 fflush，数据留在缓冲区，终端看不到变化 */
        usleep(100000);
    }
    printf("\n完成...\n");
}

int main(void) {
    
    test();
    return 0;
}
