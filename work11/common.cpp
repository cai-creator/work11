#include "common.h"

// 初始化控制台编码，解决Windows中文乱码
void init_console() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
}