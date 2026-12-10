#ifndef COMMON_H
#define COMMON_H

#define MAX_RECORDS 1000

typedef struct
{
    int id;
    char date[11];
    char name[50];
    char category[20];
    int amount;
} Expense;

#endif