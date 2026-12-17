#include "../include/common.h"
#include "../include/expense.h"

// 依 ID 尋找消費紀錄，找到回傳陣列索引，找不到回傳 -1
int findExpense(const Expense records[], int count,
    int id)
{
    int i;

    // 只搜尋目前有效的 records[0] 到 records[count - 1]
    for (i = 0; i < count; i++)
    {
        if (records[i].id == id)
        {
            return i;
        }
    }

    return -1;
}

// 新增一筆消費紀錄，成功回傳 1，失敗回傳 0
int addExpense(Expense records[], int* count,
    Expense newExpense)
{
    // 陣列已滿，不能再新增
    if (*count >= MAX_RECORDS)
    {
        return 0;
    }

    // 金額必須大於 0
    if (newExpense.amount <= 0)
    {
        return 0;
    }

    // ID 必須大於 0
    if (newExpense.id <= 0)
    {
        return 0;
    }

    // ID 不能和現有紀錄重複
    if (findExpense(records, *count, newExpense.id) != -1)
    {
        return 0;
    }

    // 全部檢查通過後，放到目前最後一筆的下一個位置
    records[*count] = newExpense;
    (*count)++;

    return 1;
}

// 依 ID 刪除一筆消費紀錄，成功回傳 1，找不到回傳 0
int deleteExpense(Expense records[], int* count,
    int id)
{
    int index;
    int i;

    index = findExpense(records, *count, id);

    // 找不到要刪除的紀錄，資料不變
    if (index == -1)
    {
        return 0;
    }

    // 後面的紀錄依序往前移一格，保持原本順序
    for (i = index; i < *count - 1; i++)
    {
        records[i] = records[i + 1];
    }

    (*count)--;

    return 1;
}
