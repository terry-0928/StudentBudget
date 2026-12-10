#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "../include/common.h"
#include "../include/database.h"
#include "../libraries/sqlite/sqlite3.h"

// 資料庫連線
static sqlite3 *g_db = NULL;
static char g_error[256] = "";

static void setErrorText(const char *message)
{
    snprintf(g_error, sizeof g_error, "%s", message);
}

static void setSqlError(const char *where)
{
    if (g_db != NULL)
        snprintf(g_error, sizeof g_error, "%s: %s", where, sqlite3_errmsg(g_db));
    else
        snprintf(g_error, sizeof g_error, "%s", where);
}

const char *dbLastError(void)
{
    return g_error;
}

static int requireOpen(void)
{
    if (g_db == NULL)
    {
        setErrorText("database is not open");
        return 0;
    }
    return 1;
}

static int execSql(const char *sql, const char *where)
{
    if (sqlite3_exec(g_db, sql, NULL, NULL, NULL) != SQLITE_OK)
    {
        setSqlError(where);
        return 0;
    }
    return 1;
}

static void rollback(void)
{
    sqlite3_exec(g_db, "ROLLBACK;", NULL, NULL, NULL);
}

// 檢查字串有沒有 '\0' 結尾
static int isTerminated(const char text[], size_t size)
{
    return memchr(text, '\0', size) != NULL;
}

static int isValidExpense(const Expense *e)
{
    if (e == NULL)
    {
        setErrorText("expense is NULL");
        return 0;
    }
    if (e->id <= 0)
    {
        setErrorText("id must be greater than 0");
        return 0;
    }
    if (e->amount <= 0)
    {
        setErrorText("amount must be greater than 0");
        return 0;
    }
    if (!isTerminated(e->date, sizeof e->date) ||
        !isTerminated(e->name, sizeof e->name) ||
        !isTerminated(e->category, sizeof e->category))
    {
        setErrorText("string field is not terminated");
        return 0;
    }
    return 1;
}

// 月份格式 YYYY-MM
static int isValidMonth(const char month[])
{
    int i;
    int mm;

    if (month == NULL || strlen(month) != 7 || month[4] != '-')
        return 0;
    for (i = 0; i < 7; i++)
    {
        if (i != 4 && (month[i] < '0' || month[i] > '9'))
            return 0;
    }
    mm = (month[5] - '0') * 10 + (month[6] - '0');
    return mm >= 1 && mm <= 12;
}

// 複製文字欄位，太長就失敗
static int copyColumnText(sqlite3_stmt *st, int column, char dest[], size_t destSize)
{
    const unsigned char *text = sqlite3_column_text(st, column);
    int bytes = sqlite3_column_bytes(st, column);

    if (text == NULL || bytes < 0 || (size_t)bytes >= destSize)
        return 0;
    memcpy(dest, text, (size_t)bytes);
    dest[bytes] = '\0';
    return 1;
}

static int insertOne(const Expense *e)
{
    sqlite3_stmt *st = NULL;
    int ok = 0;

    if (!isValidExpense(e))
        return 0;

    if (sqlite3_prepare_v2(g_db,
            "INSERT INTO expenses(id, date, name, category, amount) "
            "VALUES(?, ?, ?, ?, ?);", -1, &st, NULL) != SQLITE_OK)
    {
        setSqlError("prepare insert");
        return 0;
    }

    sqlite3_bind_int(st, 1, e->id);
    sqlite3_bind_text(st, 2, e->date, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, e->name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, e->category, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(st, 5, e->amount);

    if (sqlite3_step(st) == SQLITE_DONE)
        ok = 1;
    else
        setSqlError("insert expense");

    sqlite3_finalize(st);
    return ok;
}

// next_id 只增不減，刪掉的 id 不會重複使用
static int raiseNextId(sqlite3_int64 candidate)
{
    sqlite3_stmt *st = NULL;
    int ok = 0;

    if (sqlite3_prepare_v2(g_db,
            "INSERT INTO app_meta(key, value) VALUES('next_id', ?) "
            "ON CONFLICT(key) DO UPDATE SET value = MAX(value, excluded.value);",
            -1, &st, NULL) != SQLITE_OK)
    {
        setSqlError("prepare next_id");
        return 0;
    }

    sqlite3_bind_int64(st, 1, candidate);
    if (sqlite3_step(st) == SQLITE_DONE)
        ok = 1;
    else
        setSqlError("update next_id");

    sqlite3_finalize(st);
    return ok;
}

int dbOpen(const char filename[])
{
    if (filename == NULL || filename[0] == '\0')
    {
        setErrorText("filename is empty");
        return 0;
    }
    if (g_db != NULL)
    {
        setErrorText("database is already open");
        return 0;
    }

    if (sqlite3_open_v2(filename, &g_db,
            SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, NULL) != SQLITE_OK)
    {
        setSqlError("open database");
        sqlite3_close(g_db);
        g_db = NULL;
        return 0;
    }

    if (!execSql(
            "CREATE TABLE IF NOT EXISTS expenses ("
            "  id       INTEGER PRIMARY KEY CHECK (id > 0),"
            "  date     TEXT    NOT NULL,"
            "  name     TEXT    NOT NULL,"
            "  category TEXT    NOT NULL,"
            "  amount   INTEGER NOT NULL CHECK (amount > 0));"
            "CREATE TABLE IF NOT EXISTS budgets ("
            "  month  TEXT    PRIMARY KEY,"
            "  amount INTEGER NOT NULL CHECK (amount >= 0));"
            "CREATE TABLE IF NOT EXISTS app_meta ("
            "  key   TEXT    PRIMARY KEY,"
            "  value INTEGER NOT NULL);",
            "create tables"))
    {
        sqlite3_close(g_db);
        g_db = NULL;
        return 0;
    }

    g_error[0] = '\0';
    return 1;
}

void dbClose(void)
{
    if (g_db != NULL)
    {
        sqlite3_close(g_db);
        g_db = NULL;
    }
}

int dbLoadExpenses(Expense records[], int maxCount, int *count)
{
    sqlite3_stmt *st = NULL;
    Expense *buffer = NULL;
    int n = 0;
    int rc;
    int ok = 0;

    if (!requireOpen())
        return 0;
    if (records == NULL || count == NULL || maxCount < 0)
    {
        setErrorText("invalid argument");
        return 0;
    }

    // 先讀到 buffer，全部成功才複製回 records
    buffer = (Expense *)malloc(sizeof(Expense) * (size_t)(maxCount > 0 ? maxCount : 1));
    if (buffer == NULL)
    {
        setErrorText("out of memory");
        return 0;
    }

    if (sqlite3_prepare_v2(g_db,
            "SELECT id, date, name, category, amount FROM expenses ORDER BY id;",
            -1, &st, NULL) != SQLITE_OK)
    {
        setSqlError("prepare load");
        free(buffer);
        return 0;
    }

    while ((rc = sqlite3_step(st)) == SQLITE_ROW)
    {
        sqlite3_int64 id = sqlite3_column_int64(st, 0);
        sqlite3_int64 amount = sqlite3_column_int64(st, 4);
        Expense *e;

        if (n >= maxCount)
        {
            setErrorText("too many records for the array");
            goto done;
        }
        e = &buffer[n];
        if (id <= 0 || id > INT_MAX || amount <= 0 || amount > INT_MAX)
        {
            setErrorText("invalid id or amount in database");
            goto done;
        }
        e->id = (int)id;
        e->amount = (int)amount;
        if (!copyColumnText(st, 1, e->date, sizeof e->date) ||
            !copyColumnText(st, 2, e->name, sizeof e->name) ||
            !copyColumnText(st, 3, e->category, sizeof e->category))
        {
            setErrorText("text field in database is too long");
            goto done;
        }
        n++;
    }

    if (rc != SQLITE_DONE)
    {
        setSqlError("load expenses");
        goto done;
    }

    if (n > 0)
        memcpy(records, buffer, sizeof(Expense) * (size_t)n);
    *count = n;
    ok = 1;

done:
    sqlite3_finalize(st);
    free(buffer);
    return ok;
}

int dbInsertExpense(const Expense *expense)
{
    if (!requireOpen())
        return 0;
    if (!isValidExpense(expense))
        return 0;

    if (!execSql("BEGIN IMMEDIATE;", "begin insert"))
        return 0;
    if (!insertOne(expense) || !raiseNextId((sqlite3_int64)expense->id + 1))
    {
        rollback();
        return 0;
    }
    if (!execSql("COMMIT;", "commit insert"))
    {
        rollback();
        return 0;
    }
    return 1;
}

int dbDeleteExpense(int id)
{
    sqlite3_stmt *st = NULL;
    int ok = 0;

    if (!requireOpen())
        return 0;
    if (id <= 0)
    {
        setErrorText("id must be greater than 0");
        return 0;
    }

    if (sqlite3_prepare_v2(g_db, "DELETE FROM expenses WHERE id = ?;",
            -1, &st, NULL) != SQLITE_OK)
    {
        setSqlError("prepare delete");
        return 0;
    }

    sqlite3_bind_int(st, 1, id);
    if (sqlite3_step(st) != SQLITE_DONE)
        setSqlError("delete expense");
    else if (sqlite3_changes(g_db) == 0)
        setErrorText("id not found");
    else
        ok = 1;

    sqlite3_finalize(st);
    return ok;
}

int dbSaveAllExpenses(const Expense records[], int count)
{
    int i;
    int maxId = 0;

    if (!requireOpen())
        return 0;
    if (count < 0 || count > MAX_RECORDS || (count > 0 && records == NULL))
    {
        setErrorText("invalid argument");
        return 0;
    }

    if (!execSql("BEGIN IMMEDIATE;", "begin save all"))
        return 0;

    if (!execSql("DELETE FROM expenses;", "clear expenses"))
    {
        rollback();
        return 0;
    }

    for (i = 0; i < count; i++)
    {
        if (!insertOne(&records[i]))
        {
            rollback();
            return 0;
        }
        if (records[i].id > maxId)
            maxId = records[i].id;
    }

    if (!raiseNextId((sqlite3_int64)maxId + 1) ||
        !execSql("COMMIT;", "commit save all"))
    {
        rollback();
        return 0;
    }
    return 1;
}

int dbGetNextId(int *nextId)
{
    sqlite3_stmt *st = NULL;
    int ok = 0;

    if (!requireOpen())
        return 0;
    if (nextId == NULL)
    {
        setErrorText("invalid argument");
        return 0;
    }

    if (sqlite3_prepare_v2(g_db,
            "SELECT MAX(COALESCE((SELECT value FROM app_meta WHERE key = 'next_id'), 1),"
            "           COALESCE((SELECT MAX(id) FROM expenses), 0) + 1);",
            -1, &st, NULL) != SQLITE_OK)
    {
        setSqlError("prepare next id");
        return 0;
    }

    if (sqlite3_step(st) == SQLITE_ROW)
    {
        sqlite3_int64 value = sqlite3_column_int64(st, 0);
        if (value >= 1 && value <= INT_MAX)
        {
            *nextId = (int)value;
            ok = 1;
        }
        else
        {
            setErrorText("no id available");
        }
    }
    else
    {
        setSqlError("read next id");
    }

    sqlite3_finalize(st);
    return ok;
}

int dbLoadBudget(const char month[], int defaultBudget, int *budget)
{
    sqlite3_stmt *st = NULL;
    int rc;
    int ok = 0;

    if (!requireOpen())
        return 0;
    if (!isValidMonth(month) || budget == NULL)
    {
        setErrorText("invalid month or argument");
        return 0;
    }

    if (sqlite3_prepare_v2(g_db, "SELECT amount FROM budgets WHERE month = ?;",
            -1, &st, NULL) != SQLITE_OK)
    {
        setSqlError("prepare load budget");
        return 0;
    }

    sqlite3_bind_text(st, 1, month, -1, SQLITE_TRANSIENT);
    rc = sqlite3_step(st);
    if (rc == SQLITE_ROW)
    {
        sqlite3_int64 value = sqlite3_column_int64(st, 0);
        if (value >= 0 && value <= INT_MAX)
        {
            *budget = (int)value;
            ok = 1;
        }
        else
        {
            setErrorText("invalid budget in database");
        }
    }
    else if (rc == SQLITE_DONE)
    {
        *budget = defaultBudget;
        ok = 1;
    }
    else
    {
        setSqlError("load budget");
    }

    sqlite3_finalize(st);
    return ok;
}

int dbSaveBudget(const char month[], int budget)
{
    sqlite3_stmt *st = NULL;
    int ok = 0;

    if (!requireOpen())
        return 0;
    if (!isValidMonth(month) || budget < 0)
    {
        setErrorText("invalid month or budget");
        return 0;
    }

    if (sqlite3_prepare_v2(g_db,
            "INSERT INTO budgets(month, amount) VALUES(?, ?) "
            "ON CONFLICT(month) DO UPDATE SET amount = excluded.amount;",
            -1, &st, NULL) != SQLITE_OK)
    {
        setSqlError("prepare save budget");
        return 0;
    }

    sqlite3_bind_text(st, 1, month, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(st, 2, budget);
    if (sqlite3_step(st) == SQLITE_DONE)
        ok = 1;
    else
        setSqlError("save budget");

    sqlite3_finalize(st);
    return ok;
}
