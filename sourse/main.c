#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "../include/common.h"
#include "../include/gui.h"
#include "../tests/tests.h"

// 測試模式：--test-expense / --test-finance / --test-database
static int runTestMode(const char *option)
{
    int failed;

    if (strcmp(option, "--test-expense") == 0)
        failed = runExpenseTests();
    else if (strcmp(option, "--test-finance") == 0)
        failed = runFinanceTests();
    else if (strcmp(option, "--test-database") == 0)
        failed = runDatabaseTests();
    else
    {
        printf("Unknown option: %s\n", option);
        printf("Use --test-expense, --test-finance or --test-database\n");
        return 2;
    }
    return failed == 0 ? 0 : 1;
}

// 把工作目錄切到 Project1.exe 所在的資料夾，資料庫和 CSV 都存在那裡
// （用寬字元版本，路徑有中文也沒問題）
static void useProgramFolder(void)
{
    wchar_t path[1024];
    DWORD len = GetModuleFileNameW(NULL, path, 1024);
    wchar_t *slash;

    if (len == 0 || len >= 1024)
        return;
    slash = wcsrchr(path, L'\\');
    if (slash != NULL)
    {
        *slash = L'\0';
        SetCurrentDirectoryW(path);
    }
}

int main(int argc, char *argv[])
{
    if (argc > 1)
    {
        return runTestMode(argv[1]);
    }

    useProgramFolder();
    FreeConsole();      // 圖形介面不需要黑色主控台視窗
    return runGui();
}
