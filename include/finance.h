#ifndef FINANCE_H
#define FINANCE_H

#include "common.h"

long long calculateTotal(const Expense records[], int count);

long long calculateCategory(const Expense records[], int count,
    const char category[]);

long long calculateRemaining(const Expense records[], int count,
    int budget);

int exportCSV(const Expense records[], int count,
    const char filename[]);

#endif