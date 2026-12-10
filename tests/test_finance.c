#include <stdio.h>
#include <string.h>
#include "../include/common.h"
#include "../include/finance.h"
#include "tests.h"

// finance.c 測試，CSV 測試檔測完會刪除

#define TEST_CSV "test_export.csv"
#define BAD_PATH_CSV "no_such_folder_for_test/export.csv"

enum { FN_TOTAL, FN_CATEGORY, FN_REMAINING, FN_EXPORT, FN_COUNT };

static const char *const FN_NAMES[FN_COUNT] = {
    "calculateTotal", "calculateCategory", "calculateRemaining", "exportCSV"
};

static int g_total;
static int g_passed;
static int g_fnTotal[FN_COUNT];
static int g_fnPassed[FN_COUNT];

static void report(int fn, int passed, const char *description)
{
    g_total++;
    g_fnTotal[fn]++;
    if (passed)
    {
        g_passed++;
        g_fnPassed[fn]++;
    }
    printf("Test %02d: %s  %-18s %s\n", g_total, passed ? "PASS" : "FAIL",
           FN_NAMES[fn], description);
}

static Expense makeExpense(int id, const char *date, const char *name,
                           const char *category, int amount)
{
    Expense e;
    memset(&e, 0, sizeof e);
    e.id = id;
    snprintf(e.date, sizeof e.date, "%s", date);
    snprintf(e.name, sizeof e.name, "%s", name);
    snprintf(e.category, sizeof e.category, "%s", category);
    e.amount = amount;
    return e;
}

// 5 筆固定測試資料，總和 560；Food 185
static int makeFixture(Expense records[])
{
    records[0] = makeExpense(1, "2026-12-01", "Lunch", "Food", 120);
    records[1] = makeExpense(2, "2026-12-02", "MRT", "Transport", 30);
    records[2] = makeExpense(3, "2026-12-03", "Coffee", "Food", 65);
    records[3] = makeExpense(4, "2026-12-05", "Movie", "Entertainment", 300);
    records[4] = makeExpense(6, "2026-12-06", "Notebook", "Shopping", 45);
    return 5;
}

// 逐行比對 CSV 內容
static int csvEquals(const char *filename, const char *const expected[], int lines)
{
    FILE *fp = fopen(filename, "r");
    char buffer[256];
    int n = 0;
    int ok = 1;

    if (fp == NULL)
        return 0;

    while (fgets(buffer, sizeof buffer, fp) != NULL)
    {
        buffer[strcspn(buffer, "\r\n")] = '\0';
        if (n >= lines || strcmp(buffer, expected[n]) != 0)
            ok = 0;
        n++;
    }
    fclose(fp);
    return ok && n == lines;
}

static int fileExists(const char *filename)
{
    FILE *fp = fopen(filename, "r");
    if (fp == NULL)
        return 0;
    fclose(fp);
    return 1;
}

int runFinanceTests(void)
{
    Expense records[MAX_RECORDS];
    Expense before[MAX_RECORDS];
    int count;
    int ok;
    int i;

    g_total = 0;
    g_passed = 0;
    memset(g_fnTotal, 0, sizeof g_fnTotal);
    memset(g_fnPassed, 0, sizeof g_fnPassed);
    remove(TEST_CSV);

    printf("===== Finance Module Test =====\n\n");

    count = makeFixture(records);
    memcpy(before, records, sizeof(Expense) * (size_t)count);
    // calculateTotal

    // 1. 正確計算總支出（含超過 int 範圍的總和）
    {
        Expense big[3];
        big[0] = makeExpense(1, "2026-12-01", "Laptop", "Shopping", 2000000000);
        big[1] = makeExpense(2, "2026-12-02", "Laptop", "Shopping", 2000000000);
        big[2] = makeExpense(3, "2026-12-03", "Laptop", "Shopping", 2000000000);
        ok = calculateTotal(records, count) == 560 &&
             calculateTotal(big, 3) == 6000000000LL &&
             calculateTotal(records, 2) == 150 &&
             memcmp(records, before, sizeof(Expense) * (size_t)count) == 0;
    }
    report(FN_TOTAL, ok, "total of 5 records = 560; large sum uses long long");

    // 2. 空陣列
    ok = calculateTotal(records, 0) == 0;
    report(FN_TOTAL, ok, "empty array total = 0");
    // calculateCategory

    // 3. 指定類別
    ok = calculateCategory(records, count, "Food") == 185 &&
         calculateCategory(records, count, "Transport") == 30 &&
         calculateCategory(records, count, "Entertainment") == 300 &&
         calculateCategory(records, count, "Shopping") == 45 &&
         memcmp(records, before, sizeof(Expense) * (size_t)count) == 0;
    report(FN_CATEGORY, ok, "Food 185, Transport 30, Entertainment 300, Shopping 45");

    // 4. 不存在或不完全相符的類別
    ok = calculateCategory(records, count, "Others") == 0 &&
         calculateCategory(records, count, "food") == 0 &&
         calculateCategory(records, count, "Foo") == 0 &&
         calculateCategory(records, count, "Food ") == 0 &&
         calculateCategory(records, 0, "Food") == 0;
    report(FN_CATEGORY, ok, "missing or not exactly matching category = 0");
    // calculateRemaining

    // 5. 剩餘預算
    ok = calculateRemaining(records, count, 10000) == 9440 &&
         calculateRemaining(records, count, 560) == 0 &&
         calculateRemaining(records, 0, 3000) == 3000;
    report(FN_REMAINING, ok, "budget 10000 - 560 = 9440; exact budget = 0");

    // 6. 超出預算回傳負數
    ok = calculateRemaining(records, count, 500) == -60 &&
         calculateRemaining(records, count, 0) == -560;
    report(FN_REMAINING, ok, "over budget returns negative (500 -> -60)");
    // exportCSV

    // 7. 正常匯出
    remove(TEST_CSV);
    ok = exportCSV(records, count, TEST_CSV) == 1 && fileExists(TEST_CSV);
    report(FN_EXPORT, ok, "export returns 1 and creates the file");

    // 8. 標題與內容
    {
        static const char *const expected[] = {
            "ID,Date,Name,Category,Amount",
            "1,2026-12-01,Lunch,Food,120",
            "2,2026-12-02,MRT,Transport,30",
            "3,2026-12-03,Coffee,Food,65",
            "4,2026-12-05,Movie,Entertainment,300",
            "6,2026-12-06,Notebook,Shopping,45"
        };
        static const char *const headerOnly[] = { "ID,Date,Name,Category,Amount" };

        ok = csvEquals(TEST_CSV, expected, 6);
        remove(TEST_CSV);
        ok = ok && exportCSV(records, 0, TEST_CSV) == 1 && csvEquals(TEST_CSV, headerOnly, 1);
    }
    report(FN_EXPORT, ok, "header and 5 data rows match; empty array = header only");

    // 9. 無效路徑
    ok = exportCSV(records, count, BAD_PATH_CSV) == 0;
    report(FN_EXPORT, ok, "invalid path (missing folder) returns 0");

    // 10. 特殊字元
    {
        Expense special[3];
        static const char *const expected[] = {
            "ID,Date,Name,Category,Amount",
            "1,2026-12-07,\"Coffee, large\",Food,80",
            "2,2026-12-08,\"5\"\" pizza\",Food,150",
            "3,2026-12-09,\"Book \"\"C, 2nd\"\"\",Shopping,520"
        };
        special[0] = makeExpense(1, "2026-12-07", "Coffee, large", "Food", 80);
        special[1] = makeExpense(2, "2026-12-08", "5\" pizza", "Food", 150);
        special[2] = makeExpense(3, "2026-12-09", "Book \"C, 2nd\"", "Shopping", 520);
        remove(TEST_CSV);
        ok = exportCSV(special, 3, TEST_CSV) == 1 && csvEquals(TEST_CSV, expected, 4);
    }
    report(FN_EXPORT, ok, "comma and double quote in name are quoted correctly");

    remove(TEST_CSV);
    // 依函式彙總
    printf("\n----- Result by function -----\n");
    for (i = 0; i < FN_COUNT; i++)
    {
        printf("%-18s %s  (%d/%d)\n", FN_NAMES[i],
               g_fnPassed[i] == g_fnTotal[i] ? "PASS" : "FAIL",
               g_fnPassed[i], g_fnTotal[i]);
    }

    printf("\nResult: %d/%d tests passed.\n", g_passed, g_total);
    return g_total - g_passed;
}
