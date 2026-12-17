#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../include/app.h"
#include "../include/database.h"
#include "../include/expense.h"
#include "../include/finance.h"

const char *const CATEGORY_NAMES[CATEGORY_COUNT] =
{
    "Food", "Transport", "Shopping", "Entertainment", "Others"
};

// ---------- 工具 ----------

static int isLeapYear(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

static int daysInMonth(int year, int month)
{
    static const int days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month == 2 && isLeapYear(year))
        return 29;
    return days[month - 1];
}

static int isDigit(char c)
{
    return c >= '0' && c <= '9';
}

// 日期必須是 YYYY-MM-DD 而且真的存在（例如 2026-02-30 不行）
int isValidDate(const char date[])
{
    int i, year, month, day;

    if (date == NULL || strlen(date) != 10 || date[4] != '-' || date[7] != '-')
        return 0;
    for (i = 0; i < 10; i++)
    {
        if (i != 4 && i != 7 && !isDigit(date[i]))
            return 0;
    }
    year = atoi(date);
    month = (date[5] - '0') * 10 + (date[6] - '0');
    day = (date[8] - '0') * 10 + (date[9] - '0');
    if (year < 1900 || year > 2100 || month < 1 || month > 12)
        return 0;
    return day >= 1 && day <= daysInMonth(year, month);
}

// 只接受 0~9 組成的整數，最大 999999999
int parseNumber(const char text[], int allowZero, int *value)
{
    int i, len, result = 0;

    if (text == NULL || value == NULL)
        return 0;
    len = (int)strlen(text);
    if (len == 0 || len > 9)
        return 0;
    for (i = 0; i < len; i++)
    {
        if (!isDigit(text[i]))
            return 0;
        result = result * 10 + (text[i] - '0');
    }
    if (result == 0 && !allowZero)
        return 0;
    *value = result;
    return 1;
}

void todayString(char date[11])
{
    time_t now = time(NULL);
    struct tm local;

    localtime_s(&local, &now);
    strftime(date, 11, "%Y-%m-%d", &local);
}

// 金額加上千分位，例如 NT$ 12,345
void formatMoney(long long value, char out[], size_t outSize)
{
    char digits[32], grouped[48];
    unsigned long long v = value < 0 ? 0ULL - (unsigned long long)value : (unsigned long long)value;
    int len, i, j = 0;

    snprintf(digits, sizeof(digits), "%llu", v);
    len = (int)strlen(digits);
    for (i = 0; i < len; i++)
    {
        grouped[j++] = digits[i];
        if ((len - i - 1) % 3 == 0 && i != len - 1)
            grouped[j++] = ',';
    }
    grouped[j] = '\0';
    snprintf(out, outSize, "%sNT$ %s", value < 0 ? "-" : "", grouped);
}

static const char *plural(int n)
{
    return n == 1 ? "" : "s";
}

static int isValidMonthText(const char month[])
{
    char date[11];

    if (month == NULL || strlen(month) != 7)
        return 0;
    snprintf(date, sizeof(date), "%s-01", month);
    return isValidDate(date);
}

// 去掉名稱前後的空白，結果放進 out；太長回傳 0
static int trimName(const char name[], char out[], size_t outSize)
{
    size_t start = 0, end;

    out[0] = '\0';
    if (name == NULL)
        return 1;
    end = strlen(name);
    while (start < end && name[start] == ' ')
        start++;
    while (end > start && name[end - 1] == ' ')
        end--;
    if (end - start >= outSize)
        return 0;
    memcpy(out, name + start, end - start);
    out[end - start] = '\0';
    return 1;
}

// ---------- 月份篩選 ----------

static int compareByDate(const void *a, const void *b)
{
    const Expense *x = (const Expense *)a;
    const Expense *y = (const Expense *)b;
    int result = strcmp(x->date, y->date);

    if (result != 0)
        return result;
    return (x->id > y->id) - (x->id < y->id);
}

// 從全部紀錄挑出目前月份的資料，依日期排序
static void rebuildView(AppData *app)
{
    int i;

    app->viewCount = 0;
    for (i = 0; i < app->allCount; i++)
    {
        if (strncmp(app->all[i].date, app->month, 7) == 0)
            app->view[app->viewCount++] = app->all[i];
    }
    qsort(app->view, (size_t)app->viewCount, sizeof(Expense), compareByDate);
}

// 資料不一致時，以資料庫為準重新讀取
static void reloadFromDatabase(AppData *app)
{
    int count = 0;

    if (dbLoadExpenses(app->all, MAX_RECORDS, &count))
        app->allCount = count;
    rebuildView(app);
}

// ---------- 開啟與月份 ----------

int appInit(AppData *app, const char dbFile[], char msg[], size_t msgSize)
{
    char today[11], month[8];

    memset(app, 0, sizeof(*app));
    if (!dbOpen(dbFile))
    {
        snprintf(msg, msgSize, "Database error: %s", dbLastError());
        return 0;
    }
    if (!dbLoadExpenses(app->all, MAX_RECORDS, &app->allCount))
    {
        snprintf(msg, msgSize, "Cannot read records: %s", dbLastError());
        dbClose();
        return 0;
    }

    todayString(today);
    memcpy(month, today, 7);
    month[7] = '\0';
    if (!appSelectMonth(app, month, msg, msgSize))
    {
        dbClose();
        return 0;
    }
    snprintf(msg, msgSize, "Loaded %d record%s.", app->allCount, plural(app->allCount));
    return 1;
}

void appClose(void)
{
    dbClose();
}

int appSelectMonth(AppData *app, const char month[], char msg[], size_t msgSize)
{
    int budget = DEFAULT_BUDGET;

    if (!isValidMonthText(month))
    {
        snprintf(msg, msgSize, "Invalid month.");
        return 0;
    }
    if (!dbLoadBudget(month, DEFAULT_BUDGET, &budget))
    {
        snprintf(msg, msgSize, "Cannot read budget: %s", dbLastError());
        return 0;
    }
    snprintf(app->month, sizeof(app->month), "%s", month);
    app->budget = budget;
    rebuildView(app);
    msg[0] = '\0';
    return 1;
}

int appChangeMonth(AppData *app, int delta, char msg[], size_t msgSize)
{
    char month[8];
    int year = atoi(app->month);
    int mon = (app->month[5] - '0') * 10 + (app->month[6] - '0');

    mon += delta;
    while (mon > 12)
    {
        mon -= 12;
        year++;
    }
    while (mon < 1)
    {
        mon += 12;
        year--;
    }
    if (year < 1900 || year > 2100)
    {
        snprintf(msg, msgSize, "Month out of range.");
        return 0;
    }
    snprintf(month, sizeof(month), "%04d-%02d", year, mon);
    return appSelectMonth(app, month, msg, msgSize);
}

// ---------- 新增、刪除、預算、匯出 ----------

int appAddExpense(AppData *app, const char date[], const char name[], int category,
                  const char amountText[], char msg[], size_t msgSize)
{
    Expense e;
    char cleanName[sizeof(e.name)];
    char month[8], money[48];
    int amount, id, i;

    if (!trimName(name, cleanName, sizeof(cleanName)))
    {
        snprintf(msg, msgSize, "Name is too long (max %d characters).", (int)sizeof(e.name) - 1);
        return 0;
    }
    if (!isValidDate(date))
    {
        snprintf(msg, msgSize, "Date must be a real date in YYYY-MM-DD format.");
        return 0;
    }
    if (cleanName[0] == '\0')
    {
        snprintf(msg, msgSize, "Please enter a name.");
        return 0;
    }
    for (i = 0; cleanName[i] != '\0'; i++)
    {
        if ((unsigned char)cleanName[i] < 32 || (unsigned char)cleanName[i] > 126)
        {
            snprintf(msg, msgSize, "Name can only use English letters, numbers and symbols.");
            return 0;
        }
    }
    if (category < 0 || category >= CATEGORY_COUNT)
    {
        snprintf(msg, msgSize, "Please choose a category.");
        return 0;
    }
    if (!parseNumber(amountText, 0, &amount))
    {
        snprintf(msg, msgSize, "Amount must be a whole number from 1 to 999,999,999.");
        return 0;
    }
    if (app->allCount >= MAX_RECORDS)
    {
        snprintf(msg, msgSize, "Record limit reached (%d records).", MAX_RECORDS);
        return 0;
    }
    if (!dbGetNextId(&id))
    {
        snprintf(msg, msgSize, "Database error: %s", dbLastError());
        return 0;
    }

    memset(&e, 0, sizeof(e));
    e.id = id;
    snprintf(e.date, sizeof(e.date), "%s", date);
    snprintf(e.name, sizeof(e.name), "%s", cleanName);
    snprintf(e.category, sizeof(e.category), "%s", CATEGORY_NAMES[category]);
    e.amount = amount;

    // 先加進陣列（expense.c），成功後再存進資料庫
    if (!addExpense(app->all, &app->allCount, e))
    {
        snprintf(msg, msgSize, "Could not add the record (addExpense in expense.c failed).");
        reloadFromDatabase(app);
        return 0;
    }
    if (!dbInsertExpense(&e))
    {
        snprintf(msg, msgSize, "Could not save: %s", dbLastError());
        reloadFromDatabase(app);
        return 0;
    }

    // 切到新紀錄所在的月份，讓使用者馬上看到
    memcpy(month, e.date, 7);
    month[7] = '\0';
    if (strcmp(month, app->month) != 0)
    {
        char ignore[128];
        if (!appSelectMonth(app, month, ignore, sizeof(ignore)))
            rebuildView(app);
    }
    else
    {
        rebuildView(app);
    }
    formatMoney(e.amount, money, sizeof(money));
    snprintf(msg, msgSize, "Added #%d %s (%s) to %s.", e.id, e.name, money, month);
    return 1;
}

int appDeleteExpense(AppData *app, int id, char msg[], size_t msgSize)
{
    char name[sizeof(((Expense *)0)->name)];
    int index = findExpense(app->all, app->allCount, id);

    if (index < 0 || index >= app->allCount || app->all[index].id != id)
    {
        snprintf(msg, msgSize, "Record #%d was not found.", id);
        return 0;
    }
    snprintf(name, sizeof(name), "%s", app->all[index].name);

    // 先從陣列刪除（expense.c），成功後再從資料庫刪除
    if (!deleteExpense(app->all, &app->allCount, id))
    {
        snprintf(msg, msgSize, "Could not delete record #%d (deleteExpense in expense.c failed).", id);
        reloadFromDatabase(app);
        return 0;
    }
    if (!dbDeleteExpense(id))
    {
        snprintf(msg, msgSize, "Could not delete from database: %s", dbLastError());
        reloadFromDatabase(app);
        return 0;
    }
    rebuildView(app);
    snprintf(msg, msgSize, "Deleted #%d %s.", id, name);
    return 1;
}

int appSetBudget(AppData *app, const char budgetText[], char msg[], size_t msgSize)
{
    char money[48];
    int budget;

    if (!parseNumber(budgetText, 1, &budget))
    {
        snprintf(msg, msgSize, "Budget must be a whole number from 0 to 999,999,999.");
        return 0;
    }
    if (!dbSaveBudget(app->month, budget))
    {
        snprintf(msg, msgSize, "Could not save budget: %s", dbLastError());
        return 0;
    }
    app->budget = budget;
    formatMoney(budget, money, sizeof(money));
    snprintf(msg, msgSize, "Budget of %s set to %s.", app->month, money);
    return 1;
}

int appExportMonth(const AppData *app, const char file[], char msg[], size_t msgSize)
{
    if (!exportCSV(app->view, app->viewCount, file))
    {
        snprintf(msg, msgSize, "Could not export %s (exportCSV in finance.c failed).", file);
        return 0;
    }
    snprintf(msg, msgSize, "Exported %d record%s to %s (next to the program).",
             app->viewCount, plural(app->viewCount), file);
    return 1;
}

// ---------- 統計 ----------

long long appTotal(const AppData *app)
{
    return calculateTotal(app->view, app->viewCount);
}

long long appCategoryTotal(const AppData *app, int category)
{
    if (category < 0 || category >= CATEGORY_COUNT)
        return 0;
    return calculateCategory(app->view, app->viewCount, CATEGORY_NAMES[category]);
}

long long appRemaining(const AppData *app)
{
    return calculateRemaining(app->view, app->viewCount, app->budget);
}
