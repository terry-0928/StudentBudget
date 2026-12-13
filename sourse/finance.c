#include <stdio.h>
#include <string.h>
#include "../include/common.h"
#include "../include/finance.h"

long long calculateTotal(const Expense records[], int count)
{
    long long total = 0;
    int i;

    if (records == NULL || count <= 0)
    {
        return 0;
    }

    for (i = 0; i < count; i++)
    {
        total += (long long)records[i].amount;
    }

    return total;
}

long long calculateCategory(const Expense records[], int count,
    const char category[])
{
    long long sum = 0;
    int i;

    if (records == NULL || category == NULL || count <= 0)
    {
        return 0;
    }

    for (i = 0; i < count; i++)
    {
        if (strcmp(records[i].category, category) == 0)
        {
            sum += (long long)records[i].amount;
        }
    }

    return sum;
}

long long calculateRemaining(const Expense records[], int count, int budget)
{
    long long spent = calculateTotal(records, count);
    return (long long)budget - spent;
}

static void writeCsvField(FILE* fp, const char* str)
{
    int needQuotes = 0;
    size_t len;
    size_t i;

    if (str == NULL)
    {
        return;
    }

    len = strlen(str);
    for (i = 0; i < len; i++)
    {
        if (str[i] == ',' || str[i] == '"' || str[i] == '\n' || str[i] == '\r')
        {
            needQuotes = 1;
            break;
        }
    }

    if (!needQuotes)
    {
        fputs(str, fp);
        return;
    }

    fputc('"', fp);
    for (i = 0; i < len; i++)
    {
        if (str[i] == '"')
        {
            fputs("\"\"", fp);
        }
        else
        {
            fputc(str[i], fp);
        }
    }
    fputc('"', fp);
}

int exportCSV(const Expense records[], int count, const char filename[])
{
    FILE* fp;
    int i;

    if (filename == NULL || (count > 0 && records == NULL))
    {
        return 0;
    }

    fp = fopen(filename, "w");
    if (fp == NULL)
    {
        return 0;
    }

    fprintf(fp, "ID,Date,Name,Category,Amount\n");

    for (i = 0; i < count; i++)
    {
        fprintf(fp, "%d,", records[i].id);
        writeCsvField(fp, records[i].date);
        fputc(',', fp);
        writeCsvField(fp, records[i].name);
        fputc(',', fp);
        writeCsvField(fp, records[i].category);
        fputc(',', fp);
        fprintf(fp, "%d\n", records[i].amount);
    }

    fclose(fp);
    return 1;
}