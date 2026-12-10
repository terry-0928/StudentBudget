#ifndef EXPENSE_H
#define EXPENSE_H

#include "common.h"

int addExpense(Expense records[], int* count,
    Expense newExpense);

int deleteExpense(Expense records[], int* count,
    int id);

int findExpense(const Expense records[], int count,
    int id);

#endif