#include <stdio.h>
#include <string.h>
#include "../include/common.h"
#include "../include/database.h"
#include "tests.h"

// 測試用資料庫，測完會刪除
#define TEST_DB "test_database.db"

static int g_total = 0;
static int g_passed = 0;

static void check(int condition, const char *description)
{
    g_total++;
    if (condition)
    {
        g_passed++;
        printf("Test %02d: PASS  %s\n", g_total, description);
    }
    else
    {
        printf("Test %02d: FAIL  %s  (%s)\n", g_total, description, dbLastError());
    }
}

static void removeTestFiles(void)
{
    remove(TEST_DB);
    remove(TEST_DB "-journal");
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
    return a->id == b->id &&
           a->amount == b->amount &&
           strcmp(a->date, b->date) == 0 &&
           strcmp(a->name, b->name) == 0 &&
           strcmp(a->category, b->category) == 0;
}

int runDatabaseTests(void)
{
    Expense samples[3];
    Expense loaded[MAX_RECORDS];
    Expense bad;
    int count = 0;
    int nextId = 0;
    int budget = 0;
    int ok;

    g_total = 0;
    g_passed = 0;
    removeTestFiles();

    samples[0] = makeExpense(1, "2026-12-01", "Lunch", "Food", 120);
    samples[1] = makeExpense(2, "2026-12-02", "MRT", "Transport", 30);
    samples[2] = makeExpense(3, "2026-12-03", "Coffee, \"large\"", "Food", 65);

    printf("===== Database Module Test =====\n\n");

    // 開啟前的操作必須失敗
    check(dbInsertExpense(&samples[0]) == 0, "insert fails before database is opened");

    // 開啟與空資料庫
    check(dbOpen(TEST_DB) == 1, "open new database file");
    count = -1;
    check(dbLoadExpenses(loaded, MAX_RECORDS, &count) == 1 && count == 0,
          "empty database loads 0 records");
    check(dbGetNextId(&nextId) == 1 && nextId == 1, "next id of empty database is 1");

    // 新增
    ok = dbInsertExpense(&samples[0]) && dbInsertExpense(&samples[1]) &&
         dbInsertExpense(&samples[2]);
    check(ok, "insert three expenses");
    check(dbInsertExpense(&samples[0]) == 0, "reject duplicate id");
    bad = makeExpense(10, "2026-12-04", "Zero", "Others", 0);
    check(dbInsertExpense(&bad) == 0, "reject zero amount");
    bad = makeExpense(11, "2026-12-04", "Negative", "Others", -50);
    check(dbInsertExpense(&bad) == 0, "reject negative amount");
    bad = makeExpense(0, "2026-12-04", "Bad id", "Others", 10);
    check(dbInsertExpense(&bad) == 0, "reject id 0");

    // 讀取
    count = 0;
    ok = dbLoadExpenses(loaded, MAX_RECORDS, &count) == 1 && count == 3 &&
         sameExpense(&loaded[0], &samples[0]) && sameExpense(&loaded[1], &samples[1]) &&
         sameExpense(&loaded[2], &samples[2]);
    check(ok, "load 3 records with identical fields (comma and quote kept)");

    // 刪除
    check(dbDeleteExpense(2) == 1, "delete existing id 2");
    check(dbDeleteExpense(99) == 0, "delete missing id 99 fails");
    count = 0;
    ok = dbLoadExpenses(loaded, MAX_RECORDS, &count) == 1 && count == 2 &&
         loaded[0].id == 1 && loaded[1].id == 3;
    check(ok, "after delete: 2 records, ids 1 and 3 unchanged");
    check(dbGetNextId(&nextId) == 1 && nextId == 4, "next id is 4 after deleting (ids not reused)");

    // 預算
    check(dbSaveBudget("2026-12", 10000) == 1 &&
          dbLoadBudget("2026-12", 0, &budget) == 1 && budget == 10000,
          "save and load budget 2026-12 = 10000");
    check(dbSaveBudget("2026-12", 12000) == 1 &&
          dbLoadBudget("2026-12", 0, &budget) == 1 && budget == 12000,
          "overwrite budget 2026-12 = 12000");
    check(dbLoadBudget("2027-01", 5000, &budget) == 1 && budget == 5000,
          "missing month returns default budget");
    check(dbSaveBudget("2026-13", 100) == 0 && dbSaveBudget("202612", 100) == 0,
          "reject invalid month format");
    check(dbSaveBudget("2026-11", -1) == 0, "reject negative budget");

    // 關閉後重新開啟，資料仍然存在
    dbClose();
    check(dbOpen(TEST_DB) == 1, "reopen database file");
    count = 0;
    ok = dbLoadExpenses(loaded, MAX_RECORDS, &count) == 1 && count == 2 &&
         sameExpense(&loaded[0], &samples[0]) && sameExpense(&loaded[1], &samples[2]);
    check(ok, "records persist after reopen");
    check(dbLoadBudget("2026-12", 0, &budget) == 1 && budget == 12000,
          "budget persists after reopen");
    check(dbGetNextId(&nextId) == 1 && nextId == 4, "next id persists after reopen");

    // 整批儲存（transaction）
    {
        Expense batch[2];
        batch[0] = makeExpense(5, "2026-12-05", "Movie", "Entertainment", 300);
        batch[1] = makeExpense(6, "2026-12-06", "Notebook", "Shopping", 45);
        count = 0;
        ok = dbSaveAllExpenses(batch, 2) == 1 &&
             dbLoadExpenses(loaded, MAX_RECORDS, &count) == 1 && count == 2 &&
             sameExpense(&loaded[0], &batch[0]) && sameExpense(&loaded[1], &batch[1]);
        check(ok, "save all replaces records in one transaction");
    }
    {
        Expense dup[2];
        dup[0] = makeExpense(7, "2026-12-07", "Bus", "Transport", 15);
        dup[1] = makeExpense(7, "2026-12-07", "Bus again", "Transport", 15);
        count = 0;
        ok = dbSaveAllExpenses(dup, 2) == 0 &&
             dbLoadExpenses(loaded, MAX_RECORDS, &count) == 1 && count == 2 &&
             loaded[0].id == 5 && loaded[1].id == 6;
        check(ok, "save all with duplicate ids fails and rolls back");
    }

    // 容量不足時不得修改原本資料
    {
        Expense small[1];
        int smallCount = 77;
        small[0] = makeExpense(42, "2000-01-01", "Untouched", "Others", 1);
        ok = dbLoadExpenses(small, 1, &smallCount) == 0 && smallCount == 77 &&
             small[0].id == 42 && strcmp(small[0].name, "Untouched") == 0;
        check(ok, "load into too small array fails without changing data");
    }

    dbClose();
    removeTestFiles();

    printf("\nResult: %d/%d tests passed.\n", g_passed, g_total);
    return g_total - g_passed;
}
