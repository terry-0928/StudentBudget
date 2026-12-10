#include <stdio.h>
#include <string.h>
#include "../include/common.h"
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

int main(int argc, char *argv[])
{
    if (argc > 1)
    {
        return runTestMode(argv[1]);
    }

    Expense records[MAX_RECORDS];
    int count = 0;
    int budget = 10000;

    printf("===== Student Budget =====\n");
    printf("Monthly Budget: %d\n", budget);
    printf("Total Records: %d\n", count);


    return 0;
}