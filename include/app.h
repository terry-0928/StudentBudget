#ifndef APP_H
#define APP_H

#include <stddef.h>
#include "common.h"

// 程式的資料與操作（不含畫面），畫面在 gui.c

#define CATEGORY_COUNT 5
#define DEFAULT_BUDGET 10000
#define MAX_INPUT_NUMBER 999999999

extern const char *const CATEGORY_NAMES[CATEGORY_COUNT];

typedef struct
{
    Expense all[MAX_RECORDS];   // 全部紀錄（和資料庫一致）
    int allCount;
    char month[8];              // 目前查看的月份 YYYY-MM
    int budget;                 // 該月預算
    Expense view[MAX_RECORDS];  // 該月的紀錄，依日期排序
    int viewCount;
} AppData;

// 以下函式成功回傳 1，失敗回傳 0，訊息寫進 msg
int appInit(AppData *app, const char dbFile[], char msg[], size_t msgSize);
void appClose(void);

int appSelectMonth(AppData *app, const char month[], char msg[], size_t msgSize);
int appChangeMonth(AppData *app, int delta, char msg[], size_t msgSize);

int appAddExpense(AppData *app, const char date[], const char name[], int category,
                  const char amountText[], char msg[], size_t msgSize);
int appDeleteExpense(AppData *app, int id, char msg[], size_t msgSize);
int appSetBudget(AppData *app, const char budgetText[], char msg[], size_t msgSize);
int appExportMonth(const AppData *app, const char file[], char msg[], size_t msgSize);

// 本月統計（呼叫 finance.c）
long long appTotal(const AppData *app);
long long appCategoryTotal(const AppData *app, int category);
long long appRemaining(const AppData *app);

// 工具
int isValidDate(const char date[]);
int parseNumber(const char text[], int allowZero, int *value);
void todayString(char date[11]);
void formatMoney(long long value, char out[], size_t outSize);   // 例如 NT$ 12,345

#endif
