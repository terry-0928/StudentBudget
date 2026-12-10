#ifndef DATABASE_H
#define DATABASE_H

#include "common.h"

// SQLite 資料庫
// 成功回傳 1，失敗回傳 0，失敗原因用 dbLastError() 查

// 開啟資料庫，檔案不存在就建立，並建立資料表
int dbOpen(const char filename[]);

// 關閉資料庫
void dbClose(void);

// 讀取全部紀錄（依 id 排序），筆數超過 maxCount 會失敗，失敗時不改動 records
int dbLoadExpenses(Expense records[], int maxCount, int *count);

// 新增一筆紀錄
int dbInsertExpense(const Expense *expense);

// 依 id 刪除一筆紀錄
int dbDeleteExpense(int id);

// 用整個陣列覆蓋資料庫中的紀錄，失敗時 rollback
int dbSaveAllExpenses(const Expense records[], int count);

// 下一個可用的 id（刪掉的 id 不會再用）
int dbGetNextId(int *nextId);

// 讀取某月份（YYYY-MM）的預算，沒有資料就用 defaultBudget
int dbLoadBudget(const char month[], int defaultBudget, int *budget);

// 儲存某月份的預算
int dbSaveBudget(const char month[], int budget);

// 最近一次的錯誤訊息
const char *dbLastError(void);

#endif
