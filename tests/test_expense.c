#include <stdio.h>
#include <string.h>
#include "../include/common.h"
#include "../include/expense.h"
#include "tests.h"

// expense.c 測試，每個函式可以分開測

enum { FN_ADD, FN_DELETE, FN_FIND, FN_COUNT };

static const char *const FN_NAMES[FN_COUNT] = { "addExpense", "deleteExpense", "findExpense" };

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
    printf("Test %02d: %s  %-14s %s\n", g_total, passed ? "PASS" : "FAIL",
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

static int sameExpense(const Expense *a, const Expense *b)
{
    return a->id == b->id && a->amount == b->amount &&
           strcmp(a->date, b->date) == 0 &&
           strcmp(a->name, b->name) == 0 &&
           strcmp(a->category, b->category) == 0;
}

// 比較前 count 筆紀錄是否完全相同
static int sameRecords(const Expense a[], const Expense b[], int count)
{
    int i;
    for (i = 0; i < count; i++)
    {
        if (!sameExpense(&a[i], &b[i]))
            return 0;
    }
    return 1;
}

// 建立 4 筆固定的測試資料，id 為 10、20、30、40
static int makeFixture(Expense records[])
{
    records[0] = makeExpense(10, "2026-12-01", "Lunch", "Food", 120);
    records[1] = makeExpense(20, "2026-12-02", "MRT", "Transport", 30);
    records[2] = makeExpense(30, "2026-12-03", "T-shirt", "Shopping", 390);
    records[3] = makeExpense(40, "2026-12-04", "Movie", "Entertainment", 300);
    return 4;
}

// 新增應該失敗的資料：回傳 0，資料不變
static int rejectedWithoutChange(Expense newExpense)
{
    Expense records[MAX_RECORDS];
    Expense before[MAX_RECORDS];
    int count = makeFixture(records);
    int result;

    memcpy(before, records, sizeof(Expense) * 4);
    result = addExpense(records, &count, newExpense);
    return result == 0 && count == 4 && sameRecords(records, before, 4);
}

// 容量測試用的大陣列，多一格當作越界檢查
static Expense g_full[MAX_RECORDS + 1];

int runExpenseTests(void)
{
    Expense records[MAX_RECORDS];
    Expense before[MAX_RECORDS];
    Expense e;
    int count;
    int ok;
    int i;

    g_total = 0;
    g_passed = 0;
    memset(g_fnTotal, 0, sizeof g_fnTotal);
    memset(g_fnPassed, 0, sizeof g_fnPassed);

    printf("===== Expense Module Test =====\n\n");
    // addExpense

    // 1. 正常新增
    count = 0;
    e = makeExpense(1, "2026-12-10", "Breakfast", "Food", 65);
    ok = addExpense(records, &count, e) == 1 && count == 1 && sameExpense(&records[0], &e);
    report(FN_ADD, ok, "add one expense (returns 1, count 1, fields copied)");

    // 2. 新增多筆
    count = 0;
    ok = 1;
    {
        Expense list[3];
        list[0] = makeExpense(1, "2026-12-01", "Lunch", "Food", 120);
        list[1] = makeExpense(2, "2026-12-02", "Bus", "Transport", 15);
        list[2] = makeExpense(5, "2026-12-03", "Notebook", "Shopping", 45);
        for (i = 0; i < 3; i++)
        {
            if (addExpense(records, &count, list[i]) != 1)
                ok = 0;
        }
        ok = ok && count == 3 && sameRecords(records, list, 3);
    }
    report(FN_ADD, ok, "add three expenses in order");

    // 3. 拒絕負數金額
    ok = rejectedWithoutChange(makeExpense(50, "2026-12-05", "Refund", "Others", -100));
    report(FN_ADD, ok, "reject negative amount, data unchanged");

    // 4. 拒絕零元
    ok = rejectedWithoutChange(makeExpense(50, "2026-12-05", "Free", "Others", 0));
    report(FN_ADD, ok, "reject zero amount, data unchanged");

    // 5. 拒絕不合法 ID（0 與負數）
    ok = rejectedWithoutChange(makeExpense(0, "2026-12-05", "Bad id", "Others", 10)) &&
         rejectedWithoutChange(makeExpense(-3, "2026-12-05", "Bad id", "Others", 10));
    report(FN_ADD, ok, "reject id 0 and id -3, data unchanged");

    // 6. 拒絕重複 ID
    ok = rejectedWithoutChange(makeExpense(30, "2026-12-05", "Same id", "Food", 10));
    report(FN_ADD, ok, "reject duplicate id 30, data unchanged");

    // 7. 拒絕超出陣列容量
    for (i = 0; i < MAX_RECORDS; i++)
        g_full[i] = makeExpense(i + 1, "2026-12-01", "Item", "Others", 1);
    g_full[MAX_RECORDS] = makeExpense(-999, "guard", "guard", "guard", -999);
    count = MAX_RECORDS;
    e = makeExpense(MAX_RECORDS + 1, "2026-12-31", "One more", "Food", 10);
    ok = addExpense(g_full, &count, e) == 0 && count == MAX_RECORDS &&
         g_full[MAX_RECORDS - 1].id == MAX_RECORDS && g_full[MAX_RECORDS].id == -999;
    report(FN_ADD, ok, "reject when array already has MAX_RECORDS (1000) records");
    // findExpense

    // 8. 查詢存在的資料
    count = makeFixture(records);
    memcpy(before, records, sizeof(Expense) * 4);
    ok = findExpense(records, count, 10) == 0 &&
         findExpense(records, count, 30) == 2 &&
         findExpense(records, count, 40) == 3 &&
         sameRecords(records, before, 4);
    report(FN_FIND, ok, "find ids 10, 30, 40 return index 0, 2, 3");

    // 9. 查詢不存在的資料（只能搜尋前 count 筆）
    ok = findExpense(records, count, 99) == -1 &&
         findExpense(records, 0, 10) == -1 &&
         findExpense(records, 3, 40) == -1;
    report(FN_FIND, ok, "missing id, empty array, id beyond count return -1");
    // deleteExpense

    // 10. 刪除存在的資料
    count = makeFixture(records);
    ok = deleteExpense(records, &count, 20) == 1 && count == 3;
    report(FN_DELETE, ok, "delete existing id 20 returns 1, count 3");

    // 11. 刪除不存在的資料
    count = makeFixture(records);
    memcpy(before, records, sizeof(Expense) * 4);
    ok = deleteExpense(records, &count, 99) == 0 && count == 4 &&
         sameRecords(records, before, 4);
    report(FN_DELETE, ok, "delete missing id 99 returns 0, data unchanged");

    // 12. 刪除後陣列順序、count 與 ID
    {
        Expense original[4];
        Expense expected[3];

        makeFixture(original);
        ok = 1;

        // 刪中間：10 30 40
        count = makeFixture(records);
        expected[0] = original[0];
        expected[1] = original[2];
        expected[2] = original[3];
        ok = ok && deleteExpense(records, &count, 20) == 1 && count == 3 &&
             sameRecords(records, expected, 3);

        // 刪第一筆：20 30 40
        count = makeFixture(records);
        ok = ok && deleteExpense(records, &count, 10) == 1 && count == 3 &&
             sameRecords(records, &original[1], 3);

        // 刪最後一筆：10 20 30
        count = makeFixture(records);
        ok = ok && deleteExpense(records, &count, 40) == 1 && count == 3 &&
             sameRecords(records, original, 3);

        // 連續刪到空
        count = makeFixture(records);
        ok = ok && deleteExpense(records, &count, 30) == 1 &&
             deleteExpense(records, &count, 10) == 1 &&
             deleteExpense(records, &count, 40) == 1 &&
             deleteExpense(records, &count, 20) == 1 && count == 0 &&
             deleteExpense(records, &count, 20) == 0 && count == 0;
    }
    report(FN_DELETE, ok, "after delete: order kept, ids unchanged (first/middle/last/all)");
    // 依函式彙總
    printf("\n----- Result by function -----\n");
    for (i = 0; i < FN_COUNT; i++)
    {
        printf("%-14s %s  (%d/%d)\n", FN_NAMES[i],
               g_fnPassed[i] == g_fnTotal[i] ? "PASS" : "FAIL",
               g_fnPassed[i], g_fnTotal[i]);
    }

    printf("\nResult: %d/%d tests passed.\n", g_passed, g_total);
    return g_total - g_passed;
}
