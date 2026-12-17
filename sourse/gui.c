#include <math.h>
#include <stdio.h>
#include <string.h>
#include "raylib.h"
#include "../include/app.h"
#include "../include/gui.h"

// ---------- 版面與顏色 ----------

#define SCREEN_W 960
#define SCREEN_H 640
#define TOPBAR_H 64
#define STATUS_H 36
#define CONTENT_BOTTOM (SCREEN_H - STATUS_H - 12)

#define ROW_H 40
#define TABLE_TOP 136
#define VISIBLE_ROWS ((CONTENT_BOTTOM - TABLE_TOP - 36) / ROW_H)

enum { PAGE_HOME, PAGE_RECORDS, PAGE_ADD, PAGE_CHART, PAGE_COUNT };
static const char *const PAGE_NAMES[PAGE_COUNT] = { "Home", "Records", "Add", "Chart" };

static const Color BG_COLOR      = { 244, 246, 250, 255 };
static const Color BAR_COLOR     = { 31, 78, 121, 255 };
static const Color CARD_COLOR    = { 255, 255, 255, 255 };
static const Color TEXT_COLOR    = { 33, 37, 41, 255 };
static const Color MUTED_COLOR   = { 108, 117, 125, 255 };
static const Color BORDER_COLOR  = { 206, 212, 218, 255 };
static const Color LIGHT_COLOR   = { 233, 236, 239, 255 };
static const Color PRIMARY_COLOR = { 31, 111, 235, 255 };
static const Color DANGER_COLOR  = { 220, 53, 69, 255 };
static const Color SUCCESS_COLOR = { 25, 135, 84, 255 };
static const Color WARNING_COLOR = { 240, 140, 0, 255 };
static const Color GRAY_COLOR    = { 134, 142, 150, 255 };

static const Color CATEGORY_COLORS[CATEGORY_COUNT] =
{
    { 239, 83, 80, 255 },   // Food
    { 66, 165, 245, 255 },  // Transport
    { 171, 71, 188, 255 },  // Shopping
    { 255, 167, 38, 255 },  // Entertainment
    { 120, 144, 156, 255 }  // Others
};

// ---------- 狀態 ----------

enum { BOX_TEXT, BOX_DATE, BOX_NUMBER };

typedef struct
{
    char text[64];
    int maxLen;
    int kind;
} TextBox;

static AppData g_app;           // 資料很大，放在全域
static int g_page = PAGE_HOME;
static char g_msg[256];
static int g_msgError;
static int g_quit;

static Font g_font, g_bold;
static int g_fontLoaded, g_boldLoaded;

static int g_blockInput;        // 確認視窗開著時，底下的按鈕不能按
static int g_wantHand, g_wantIbeam;
static int g_clickedBox;

static TextBox g_dateBox, g_nameBox, g_amountBox, g_budgetBox;
static TextBox *g_focus;
static int g_category = -1;
static int g_dateTouched;
static int g_scroll;

static int g_confirmOpen;
static int g_confirmFrame;      // 開啟確認視窗的那一幀不接受點擊
static Expense g_confirmRecord;

// ---------- 小工具 ----------

static Rectangle rect(float x, float y, float w, float h)
{
    Rectangle r = { x, y, w, h };
    return r;
}

static Vector2 vec(float x, float y)
{
    Vector2 v = { x, y };
    return v;
}

static void setMessage(const char *text, int isError)
{
    snprintf(g_msg, sizeof(g_msg), "%s", text);
    g_msgError = isError;
}

static void loadFonts(void)
{
    const char *regular = "C:/Windows/Fonts/segoeui.ttf";
    const char *bold = "C:/Windows/Fonts/segoeuib.ttf";

    g_font = GetFontDefault();
    g_bold = GetFontDefault();
    if (FileExists(regular))
    {
        g_font = LoadFontEx(regular, 64, NULL, 0);
        g_fontLoaded = IsFontValid(g_font);
        if (g_fontLoaded)
            SetTextureFilter(g_font.texture, TEXTURE_FILTER_BILINEAR);
        else
            g_font = GetFontDefault();
    }
    if (FileExists(bold))
    {
        g_bold = LoadFontEx(bold, 64, NULL, 0);
        g_boldLoaded = IsFontValid(g_bold);
        if (g_boldLoaded)
            SetTextureFilter(g_bold.texture, TEXTURE_FILTER_BILINEAR);
    }
    if (!g_boldLoaded)
        g_bold = g_font;
}

static void unloadFonts(void)
{
    if (g_boldLoaded)
        UnloadFont(g_bold);
    if (g_fontLoaded)
        UnloadFont(g_font);
}

static float spacing(float size)
{
    return g_fontLoaded ? 0.0f : size / 10.0f;
}

static float measure(const char *text, float size, int bold)
{
    return MeasureTextEx(bold ? g_bold : g_font, text, size, spacing(size)).x;
}

static void drawText(const char *text, float x, float y, float size, Color color, int bold)
{
    DrawTextEx(bold ? g_bold : g_font, text, vec(x, y), size, spacing(size), color);
}

static void drawTextRight(const char *text, float right, float y, float size, Color color, int bold)
{
    drawText(text, right - measure(text, size, bold), y, size, color, bold);
}

static void drawTextCentered(const char *text, Rectangle r, float size, Color color, int bold)
{
    float w = measure(text, size, bold);
    drawText(text, r.x + (r.width - w) / 2, r.y + (r.height - size) / 2 - 1, size, color, bold);
}

// 文字太長時截斷並加上 ...
static void fitText(const char *src, float maxWidth, float size, char out[], size_t outSize)
{
    size_t len;

    snprintf(out, outSize, "%s", src);
    if (measure(out, size, 0) <= maxWidth)
        return;
    len = strlen(out);
    while (len > 0)
    {
        len--;
        out[len] = '\0';
        if (len + 4 <= outSize)
        {
            char tmp[128];
            snprintf(tmp, sizeof(tmp), "%s...", out);
            if (measure(tmp, size, 0) <= maxWidth)
            {
                snprintf(out, outSize, "%s", tmp);
                return;
            }
        }
    }
}

static int mouseOver(Rectangle r)
{
    return !g_blockInput && CheckCollisionPointRec(GetMousePosition(), r);
}

static int button(Rectangle r, const char *label, Color color, Color textColor)
{
    int hover = mouseOver(r);

    DrawRectangleRounded(r, 0.25f, 8, color);
    if (hover)
    {
        DrawRectangleRounded(r, 0.25f, 8, Fade(WHITE, 0.18f));
        g_wantHand = 1;
    }
    drawTextCentered(label, r, 20, textColor, 1);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static void drawCard(Rectangle r)
{
    DrawRectangleRounded(r, 0.08f, 8, CARD_COLOR);
    DrawRectangleRoundedLinesEx(r, 0.08f, 8, 1.0f, BORDER_COLOR);
}

// ---------- 輸入框 ----------

static void initBox(TextBox *box, int kind, int maxLen)
{
    box->text[0] = '\0';
    box->kind = kind;
    box->maxLen = maxLen;
}

static void setBoxText(TextBox *box, const char *text)
{
    snprintf(box->text, sizeof(box->text), "%s", text);
    box->text[box->maxLen] = '\0';
}

static int acceptChar(const TextBox *box, int ch)
{
    if (box->kind == BOX_NUMBER)
        return ch >= '0' && ch <= '9';
    if (box->kind == BOX_DATE)
        return (ch >= '0' && ch <= '9') || ch == '-';
    return ch >= 32 && ch <= 126;
}

// 每個畫面更新前處理鍵盤輸入
static void handleTyping(void)
{
    int ch;

    while ((ch = GetCharPressed()) > 0)
    {
        if (g_focus != NULL && !g_confirmOpen && acceptChar(g_focus, ch))
        {
            int len = (int)strlen(g_focus->text);
            if (len < g_focus->maxLen)
            {
                g_focus->text[len] = (char)ch;
                g_focus->text[len + 1] = '\0';
                if (g_focus == &g_dateBox)
                    g_dateTouched = 1;
            }
        }
    }
    if (g_focus != NULL && !g_confirmOpen &&
        (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)))
    {
        int len = (int)strlen(g_focus->text);
        if (len > 0)
            g_focus->text[len - 1] = '\0';
        if (g_focus == &g_dateBox)
            g_dateTouched = 1;
    }
}

static void textBox(Rectangle r, TextBox *box, const char *placeholder)
{
    int focused = (g_focus == box);
    float textY = r.y + (r.height - 22) / 2;

    if (mouseOver(r))
    {
        g_wantIbeam = 1;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            g_focus = box;
            focused = 1;
        }
    }
    if (focused && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && mouseOver(r))
        g_clickedBox = 1;

    DrawRectangleRounded(r, 0.2f, 8, CARD_COLOR);
    DrawRectangleRoundedLinesEx(r, 0.2f, 8, focused ? 2.0f : 1.0f, focused ? PRIMARY_COLOR : BORDER_COLOR);
    if (box->text[0] == '\0' && !focused)
        drawText(placeholder, r.x + 12, textY, 20, GRAY_COLOR, 0);
    else
        drawText(box->text, r.x + 12, textY, 20, TEXT_COLOR, 0);

    if (focused && fmod(GetTime(), 1.0) < 0.55)
    {
        float x = r.x + 13 + measure(box->text, 20, 0);
        DrawRectangle((int)x, (int)textY, 2, 24, TEXT_COLOR);
    }
}

// ---------- 動作 ----------

static void focusBox(TextBox *box)
{
    g_focus = box;
    g_clickedBox = 1;
}

static void syncBudgetBox(void)
{
    char text[16];
    snprintf(text, sizeof(text), "%d", g_app.budget);
    setBoxText(&g_budgetBox, text);
}

static void setDefaultDate(void)
{
    char today[11], date[11];

    todayString(today);
    if (strncmp(today, g_app.month, 7) == 0)
        snprintf(date, sizeof(date), "%s", today);
    else
        snprintf(date, sizeof(date), "%s-01", g_app.month);
    setBoxText(&g_dateBox, date);
    g_dateTouched = 0;
}

static void afterMonthChanged(void)
{
    g_scroll = 0;
    syncBudgetBox();
    if (!g_dateTouched)
        setDefaultDate();
}

static void changeMonth(int delta)
{
    char msg[160];

    if (appChangeMonth(&g_app, delta, msg, sizeof(msg)))
        afterMonthChanged();
    else
        setMessage(msg, 1);
}

static void goToPage(int page)
{
    g_page = page;
    g_focus = NULL;
    if (page == PAGE_ADD)
    {
        if (!g_dateTouched)
            setDefaultDate();
        focusBox(&g_nameBox);
    }
}

static void submitAdd(void)
{
    char msg[256];
    char oldMonth[8];

    snprintf(oldMonth, sizeof(oldMonth), "%s", g_app.month);
    if (appAddExpense(&g_app, g_dateBox.text, g_nameBox.text, g_category,
                      g_amountBox.text, msg, sizeof(msg)))
    {
        setMessage(msg, 0);
        g_nameBox.text[0] = '\0';
        g_amountBox.text[0] = '\0';
        focusBox(&g_nameBox);
        if (strcmp(oldMonth, g_app.month) != 0)
            afterMonthChanged();
    }
    else
    {
        setMessage(msg, 1);
    }
}

static void clearAddForm(void)
{
    g_nameBox.text[0] = '\0';
    g_amountBox.text[0] = '\0';
    g_category = -1;
    setDefaultDate();
    focusBox(&g_nameBox);
    setMessage("Form cleared.", 0);
}

static void saveBudget(void)
{
    char msg[160];
    int ok = appSetBudget(&g_app, g_budgetBox.text, msg, sizeof(msg));

    setMessage(msg, !ok);
    if (ok)
    {
        syncBudgetBox();
        g_focus = NULL;
    }
}

static void exportMonth(void)
{
    char file[64], msg[256];

    int ok;

    snprintf(file, sizeof(file), "StudentBudget_%s.csv", g_app.month);
    ok = appExportMonth(&g_app, file, msg, sizeof(msg));
    setMessage(msg, !ok);
}

static void confirmDelete(void)
{
    char msg[160];
    int ok = appDeleteExpense(&g_app, g_confirmRecord.id, msg, sizeof(msg));
    int maxScroll;

    setMessage(msg, !ok);
    g_confirmOpen = 0;
    maxScroll = g_app.viewCount - VISIBLE_ROWS;
    if (g_scroll > maxScroll)
        g_scroll = maxScroll > 0 ? maxScroll : 0;
}

// ---------- 上方列與狀態列 ----------

static void drawTopBar(void)
{
    int i;
    Rectangle prev = rect(760, 14, 36, 36);
    Rectangle next = rect(904, 14, 36, 36);

    DrawRectangle(0, 0, SCREEN_W, TOPBAR_H, BAR_COLOR);
    drawText("StudentBudget", 20, 17, 28, WHITE, 1);

    for (i = 0; i < PAGE_COUNT; i++)
    {
        Rectangle tab = rect(240.0f + i * 112.0f, 12, 104, 40);
        int hover = mouseOver(tab);

        if (i == g_page)
            DrawRectangleRounded(tab, 0.25f, 8, WHITE);
        else if (hover)
            DrawRectangleRounded(tab, 0.25f, 8, Fade(WHITE, 0.18f));
        drawTextCentered(PAGE_NAMES[i], tab, 20, i == g_page ? BAR_COLOR : WHITE, 1);
        if (hover)
        {
            g_wantHand = 1;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                goToPage(i);
        }
    }

    if (button(prev, "<", Fade(WHITE, 0.15f), WHITE))
        changeMonth(-1);
    drawTextCentered(g_app.month, rect(796, 14, 108, 36), 22, WHITE, 1);
    if (button(next, ">", Fade(WHITE, 0.15f), WHITE))
        changeMonth(1);
}

static void drawStatusBar(void)
{
    char line[256], count[64];
    float y = SCREEN_H - STATUS_H;

    DrawRectangle(0, (int)y, SCREEN_W, STATUS_H, CARD_COLOR);
    DrawLine(0, (int)y, SCREEN_W, (int)y, BORDER_COLOR);
    snprintf(count, sizeof(count), "%d record%s saved", g_app.allCount, g_app.allCount == 1 ? "" : "s");
    drawTextRight(count, SCREEN_W - 20, y + 8, 18, MUTED_COLOR, 0);
    fitText(g_msg, 700, 18, line, sizeof(line));
    drawText(line, 20, y + 8, 18, g_msgError ? DANGER_COLOR : SUCCESS_COLOR, 0);
}

// ---------- Home ----------

static void drawStatCard(float x, const char *label, long long value, Color valueColor)
{
    char text[48];
    Rectangle r = rect(x, 136, 280, 116);

    drawCard(r);
    drawText(label, x + 22, 156, 20, MUTED_COLOR, 0);
    formatMoney(value, text, sizeof(text));
    drawText(text, x + 22, 192, 36, valueColor, 1);
}

static void drawHomePage(void)
{
    char text[128], money[48];
    long long total = appTotal(&g_app);
    long long remaining = appRemaining(&g_app);
    Rectangle bar = rect(30, 316, 900, 26);
    int i, top = -1;
    long long topValue = 0;

    snprintf(text, sizeof(text), "Overview of %s", g_app.month);
    drawText(text, 30, 82, 30, TEXT_COLOR, 1);

    drawStatCard(30, "Monthly budget", g_app.budget, TEXT_COLOR);
    drawStatCard(340, "Spent", total, TEXT_COLOR);
    drawStatCard(650, "Remaining", remaining, remaining < 0 ? DANGER_COLOR : SUCCESS_COLOR);

    // 預算使用比例
    DrawRectangleRounded(bar, 0.5f, 8, LIGHT_COLOR);
    if (g_app.budget > 0)
    {
        double ratio = (double)total / g_app.budget;
        float width = (float)(ratio > 1.0 ? 1.0 : ratio) * bar.width;
        Color color = ratio >= 1.0 ? DANGER_COLOR : (ratio >= 0.8 ? WARNING_COLOR : SUCCESS_COLOR);

        if (width > 0)
            DrawRectangleRounded(rect(bar.x, bar.y, width < 26 ? 26 : width, bar.height), 0.5f, 8, color);
        snprintf(text, sizeof(text), "Budget used: %.1f%%", ratio * 100.0);
        drawText(text, 30, 280, 22, TEXT_COLOR, 1);
        if (ratio > 1.0)
            drawTextRight("Over budget!", 930, 282, 20, DANGER_COLOR, 1);
        else if (ratio >= 0.8)
            drawTextRight("Almost used up", 930, 282, 20, WARNING_COLOR, 1);
    }
    else
    {
        drawText("No budget set for this month.", 30, 280, 22, TEXT_COLOR, 1);
    }

    for (i = 0; i < CATEGORY_COUNT; i++)
    {
        long long v = appCategoryTotal(&g_app, i);
        if (v > topValue)
        {
            topValue = v;
            top = i;
        }
    }
    snprintf(text, sizeof(text), "Records this month: %d", g_app.viewCount);
    drawText(text, 30, 362, 20, MUTED_COLOR, 0);
    if (top >= 0)
    {
        formatMoney(topValue, money, sizeof(money));
        snprintf(text, sizeof(text), "Top category: %s (%s)", CATEGORY_NAMES[top], money);
    }
    else
    {
        snprintf(text, sizeof(text), "Top category: -");
    }
    drawText(text, 340, 362, 20, MUTED_COLOR, 0);

    // 修改預算
    drawCard(rect(30, 410, 900, 150));
    snprintf(text, sizeof(text), "Set budget for %s", g_app.month);
    drawText(text, 54, 428, 22, TEXT_COLOR, 1);
    drawText("NT$", 54, 482, 20, MUTED_COLOR, 0);
    textBox(rect(100, 472, 220, 44), &g_budgetBox, "e.g. 10000");
    if (button(rect(340, 472, 160, 44), "Save budget", PRIMARY_COLOR, WHITE))
        saveBudget();
    drawText("Whole number from 0 to 999,999,999. Press Enter to save.", 520, 484, 17, MUTED_COLOR, 0);
}

// ---------- Records ----------

static void drawRecordsPage(void)
{
    static const float colX[] = { 46, 110, 240, 560, 0 };
    char text[128], money[48];
    Rectangle table = rect(30, TABLE_TOP, 900, (float)(36 + VISIBLE_ROWS * ROW_H));
    int maxScroll = g_app.viewCount - VISIBLE_ROWS;
    int i;

    if (maxScroll < 0)
        maxScroll = 0;
    if (CheckCollisionPointRec(GetMousePosition(), table) && !g_blockInput)
    {
        float wheel = GetMouseWheelMove();
        if (wheel > 0)
            g_scroll -= 1;
        else if (wheel < 0)
            g_scroll += 1;
    }
    if (g_scroll > maxScroll)
        g_scroll = maxScroll;
    if (g_scroll < 0)
        g_scroll = 0;

    snprintf(text, sizeof(text), "Records of %s", g_app.month);
    drawText(text, 30, 82, 30, TEXT_COLOR, 1);
    formatMoney(appTotal(&g_app), money, sizeof(money));
    snprintf(text, sizeof(text), "%d record%s, total %s", g_app.viewCount, g_app.viewCount == 1 ? "" : "s", money);
    drawTextRight(text, 770, 92, 20, MUTED_COLOR, 0);
    if (button(rect(790, 80, 140, 40), "Export CSV", SUCCESS_COLOR, WHITE))
        exportMonth();

    drawCard(table);
    DrawRectangleRounded(rect(30, TABLE_TOP, 900, 36), 0.2f, 8, LIGHT_COLOR);
    drawText("ID", colX[0], TABLE_TOP + 8, 18, MUTED_COLOR, 1);
    drawText("Date", colX[1], TABLE_TOP + 8, 18, MUTED_COLOR, 1);
    drawText("Name", colX[2], TABLE_TOP + 8, 18, MUTED_COLOR, 1);
    drawText("Category", colX[3], TABLE_TOP + 8, 18, MUTED_COLOR, 1);
    drawTextRight("Amount", 800, TABLE_TOP + 8, 18, MUTED_COLOR, 1);

    if (g_app.viewCount == 0)
    {
        snprintf(text, sizeof(text), "No records in %s. Use the Add page to create one.", g_app.month);
        drawTextCentered(text, rect(30, TABLE_TOP + 36, 900, 160), 20, MUTED_COLOR, 0);
        return;
    }

    for (i = 0; i < VISIBLE_ROWS && g_scroll + i < g_app.viewCount; i++)
    {
        const Expense *e = &g_app.view[g_scroll + i];
        float y = (float)(TABLE_TOP + 36 + i * ROW_H);
        Rectangle row = rect(31, y, 898, ROW_H);
        Color dot = GRAY_COLOR;
        int c;

        if (mouseOver(row))
            DrawRectangleRec(row, (Color){ 232, 240, 254, 255 });
        else if (i % 2 == 1)
            DrawRectangleRec(row, (Color){ 249, 250, 252, 255 });

        for (c = 0; c < CATEGORY_COUNT; c++)
        {
            if (strcmp(e->category, CATEGORY_NAMES[c]) == 0)
                dot = CATEGORY_COLORS[c];
        }
        snprintf(text, sizeof(text), "%d", e->id);
        drawText(text, colX[0], y + 10, 19, MUTED_COLOR, 0);
        drawText(e->date, colX[1], y + 10, 19, TEXT_COLOR, 0);
        fitText(e->name, 300, 19, text, sizeof(text));
        drawText(text, colX[2], y + 10, 19, TEXT_COLOR, 0);
        DrawCircle((int)colX[3] + 6, (int)y + 20, 6, dot);
        drawText(e->category, colX[3] + 18, y + 10, 19, TEXT_COLOR, 0);
        formatMoney(e->amount, money, sizeof(money));
        drawTextRight(money, 800, y + 10, 19, TEXT_COLOR, 1);

        if (button(rect(822, y + 6, 94, 28), "Delete", DANGER_COLOR, WHITE))
        {
            g_confirmRecord = *e;
            g_confirmOpen = 1;
            g_confirmFrame = 1;
        }
    }

    // 捲軸
    if (maxScroll > 0)
    {
        float trackH = (float)(VISIBLE_ROWS * ROW_H) - 8;
        float thumbH = trackH * VISIBLE_ROWS / g_app.viewCount;
        float thumbY = TABLE_TOP + 40 + (trackH - thumbH) * g_scroll / maxScroll;
        DrawRectangleRounded(rect(921, thumbY, 6, thumbH), 1.0f, 6, BORDER_COLOR);
        snprintf(text, sizeof(text), "Showing %d-%d of %d (scroll with mouse wheel)",
                 g_scroll + 1, g_scroll + i, g_app.viewCount);
        drawText(text, 30, (float)(table.y + table.height + 4), 16, MUTED_COLOR, 0);
    }
}

static void drawConfirmDialog(void)
{
    Rectangle box = rect(270, 210, 420, 210);
    char text[160], money[48], name[64];

    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.45f));
    DrawRectangleRounded(box, 0.08f, 8, CARD_COLOR);
    drawText("Delete this record?", box.x + 28, box.y + 24, 26, TEXT_COLOR, 1);
    fitText(g_confirmRecord.name, 360, 20, name, sizeof(name));
    formatMoney(g_confirmRecord.amount, money, sizeof(money));
    snprintf(text, sizeof(text), "#%d  %s", g_confirmRecord.id, name);
    drawText(text, box.x + 28, box.y + 72, 20, TEXT_COLOR, 0);
    snprintf(text, sizeof(text), "%s   %s   %s", g_confirmRecord.date, g_confirmRecord.category, money);
    drawText(text, box.x + 28, box.y + 100, 20, MUTED_COLOR, 0);

    g_blockInput = g_confirmFrame;
    if (button(rect(box.x + 28, box.y + 146, 170, 42), "Delete", DANGER_COLOR, WHITE))
        confirmDelete();
    else if (button(rect(box.x + 222, box.y + 146, 170, 42), "Cancel", LIGHT_COLOR, TEXT_COLOR))
        g_confirmOpen = 0;
    g_blockInput = 0;
    g_confirmFrame = 0;
}

// ---------- Add ----------

static void drawAddPage(void)
{
    int i;

    drawText("Add a record", 30, 82, 30, TEXT_COLOR, 1);
    drawCard(rect(30, 128, 900, 440));

    drawText("Date", 60, 160, 22, TEXT_COLOR, 1);
    textBox(rect(220, 150, 220, 44), &g_dateBox, "YYYY-MM-DD");
    if (button(rect(456, 150, 100, 44), "Today", LIGHT_COLOR, TEXT_COLOR))
    {
        char today[11];
        todayString(today);
        setBoxText(&g_dateBox, today);
        g_dateTouched = 1;
    }
    drawText("Format: YYYY-MM-DD", 574, 162, 18, MUTED_COLOR, 0);

    drawText("Name", 60, 230, 22, TEXT_COLOR, 1);
    textBox(rect(220, 220, 520, 44), &g_nameBox, "e.g. Lunch");
    drawText("Max 49 characters", 756, 232, 18, MUTED_COLOR, 0);

    drawText("Category", 60, 300, 22, TEXT_COLOR, 1);
    for (i = 0; i < CATEGORY_COUNT; i++)
    {
        Rectangle r = rect(220.0f + i * 136.0f, 290, 126, 44);
        int selected = (g_category == i);

        if (selected)
        {
            DrawRectangleRounded(r, 0.25f, 8, CATEGORY_COLORS[i]);
        }
        else
        {
            DrawRectangleRounded(r, 0.25f, 8, CARD_COLOR);
            DrawRectangleRoundedLinesEx(r, 0.25f, 8, 1.0f, BORDER_COLOR);
            DrawCircle((int)r.x + 16, (int)(r.y + r.height / 2), 6, CATEGORY_COLORS[i]);
        }
        if (mouseOver(r))
        {
            DrawRectangleRounded(r, 0.25f, 8, Fade(BLACK, 0.05f));
            g_wantHand = 1;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                g_category = i;
        }
        if (selected)
            drawTextCentered(CATEGORY_NAMES[i], r, 18, WHITE, 1);
        else
            drawTextCentered(CATEGORY_NAMES[i], rect(r.x + 14, r.y, r.width - 14, r.height), 18, TEXT_COLOR, 0);
    }

    drawText("Amount", 60, 370, 22, TEXT_COLOR, 1);
    drawText("NT$", 220, 372, 20, MUTED_COLOR, 0);
    textBox(rect(262, 360, 178, 44), &g_amountBox, "e.g. 120");
    drawText("Whole number greater than 0", 456, 372, 18, MUTED_COLOR, 0);

    if (button(rect(220, 440, 150, 48), "Save", PRIMARY_COLOR, WHITE))
        submitAdd();
    if (button(rect(386, 440, 120, 48), "Clear", LIGHT_COLOR, TEXT_COLOR))
        clearAddForm();
    drawText("Tab: next field    Enter: save", 220, 510, 18, MUTED_COLOR, 0);
}

// ---------- Chart ----------

static void drawChartPage(void)
{
    char text[128], money[48];
    long long total = appTotal(&g_app);
    long long values[CATEGORY_COUNT];
    Vector2 center = vec(250, 350);
    float radius = 175;
    float angle = -90.0f;
    int i, slices = 0;

    snprintf(text, sizeof(text), "Spending by category, %s", g_app.month);
    drawText(text, 30, 82, 30, TEXT_COLOR, 1);

    for (i = 0; i < CATEGORY_COUNT; i++)
    {
        values[i] = appCategoryTotal(&g_app, i);
        if (values[i] > 0)
            slices++;
    }

    if (total <= 0)
    {
        DrawCircleV(center, radius, LIGHT_COLOR);
        drawTextCentered("No spending yet", rect(center.x - 150, center.y - 20, 300, 40), 22, MUTED_COLOR, 1);
    }
    else
    {
        // 畫扇形
        for (i = 0; i < CATEGORY_COUNT; i++)
        {
            float sweep;
            if (values[i] <= 0)
                continue;
            sweep = (float)(360.0 * values[i] / total);
            DrawCircleSector(center, radius, angle, angle + sweep, (int)(sweep / 3) + 4, CATEGORY_COLORS[i]);
            angle += sweep;
        }
        // 扇形之間的白線與百分比
        angle = -90.0f;
        for (i = 0; i < CATEGORY_COUNT; i++)
        {
            float sweep, mid;
            if (values[i] <= 0)
                continue;
            sweep = (float)(360.0 * values[i] / total);
            if (slices > 1)
            {
                Vector2 edge = vec(center.x + cosf(angle * DEG2RAD) * radius,
                                   center.y + sinf(angle * DEG2RAD) * radius);
                DrawLineEx(center, edge, 3, WHITE);
            }
            if (sweep >= 18.0f)
            {
                // 只有一個類別時，百分比放在圓心
                float dist = slices > 1 ? radius * 0.62f : 0.0f;
                mid = (angle + sweep / 2) * DEG2RAD;
                snprintf(text, sizeof(text), "%.0f%%", 100.0 * values[i] / total);
                drawTextCentered(text, rect(center.x + cosf(mid) * dist - 40,
                                            center.y + sinf(mid) * dist - 14, 80, 28),
                                 22, WHITE, 1);
            }
            angle += sweep;
        }
    }

    // 圖例
    for (i = 0; i < CATEGORY_COUNT; i++)
    {
        float y = 140.0f + i * 66.0f;
        double pct = total > 0 ? 100.0 * values[i] / total : 0.0;
        Rectangle track = rect(560, y + 34, 300, 8);

        DrawRectangleRounded(rect(520, y + 4, 24, 24), 0.3f, 6, CATEGORY_COLORS[i]);
        drawText(CATEGORY_NAMES[i], 560, y + 2, 22, TEXT_COLOR, 1);
        formatMoney(values[i], money, sizeof(money));
        drawTextRight(money, 930, y + 2, 22, values[i] > 0 ? TEXT_COLOR : GRAY_COLOR, 1);
        DrawRectangleRounded(track, 1.0f, 6, LIGHT_COLOR);
        if (pct > 0)
            DrawRectangleRounded(rect(track.x, track.y, (float)(track.width * pct / 100.0) < 8 ? 8 : (float)(track.width * pct / 100.0), track.height), 1.0f, 6, CATEGORY_COLORS[i]);
        snprintf(text, sizeof(text), "%.1f%%", pct);
        drawTextRight(text, 930, y + 28, 18, MUTED_COLOR, 0);
    }
    formatMoney(total, money, sizeof(money));
    snprintf(text, sizeof(text), "Total: %s", money);
    drawText(text, 520, 480, 24, TEXT_COLOR, 1);
}

// ---------- 主迴圈 ----------

static void handleKeys(void)
{
    if (IsKeyPressed(KEY_ESCAPE))
    {
        if (g_confirmOpen)
            g_confirmOpen = 0;
        else
            g_focus = NULL;
    }
    if (g_confirmOpen)
        return;

    if (IsKeyPressed(KEY_TAB) && g_page == PAGE_ADD)
    {
        if (g_focus == &g_dateBox)
            g_focus = &g_nameBox;
        else if (g_focus == &g_nameBox)
            g_focus = &g_amountBox;
        else
            g_focus = &g_dateBox;
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
    {
        if (g_page == PAGE_ADD)
            submitAdd();
        else if (g_focus == &g_budgetBox)
            saveBudget();
    }
    if (g_focus == NULL)
    {
        if (IsKeyPressed(KEY_LEFT))
            changeMonth(-1);
        if (IsKeyPressed(KEY_RIGHT))
            changeMonth(1);
    }
}

static void drawErrorScreen(void)
{
    char line[256];

    drawText("StudentBudget could not start", 60, 200, 30, DANGER_COLOR, 1);
    fitText(g_msg, 840, 20, line, sizeof(line));
    drawText(line, 60, 250, 20, TEXT_COLOR, 0);
    if (button(rect(60, 310, 140, 44), "Close", PRIMARY_COLOR, WHITE))
        g_quit = 1;
}

int runGui(void)
{
    char msg[256];
    int ready;

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(SCREEN_W, SCREEN_H, "StudentBudget");
    SetExitKey(KEY_NULL);   // ESC 不關閉程式
    SetTargetFPS(60);
    loadFonts();

    initBox(&g_dateBox, BOX_DATE, 10);
    initBox(&g_nameBox, BOX_TEXT, 49);
    initBox(&g_amountBox, BOX_NUMBER, 9);
    initBox(&g_budgetBox, BOX_NUMBER, 9);

    // 資料庫放在程式所在的資料夾（main.c 已切換工作目錄）
    ready = appInit(&g_app, "studentbudget.db", msg, sizeof(msg));
    setMessage(msg, !ready);
    if (ready)
    {
        syncBudgetBox();
        setDefaultDate();
    }

    while (!WindowShouldClose() && !g_quit)
    {
        g_wantHand = 0;
        g_wantIbeam = 0;
        g_clickedBox = 0;

        if (ready)
        {
            handleKeys();
            handleTyping();
        }

        BeginDrawing();
        ClearBackground(BG_COLOR);

        if (!ready)
        {
            drawErrorScreen();
        }
        else
        {
            g_blockInput = g_confirmOpen;
            drawTopBar();
            switch (g_page)
            {
            case PAGE_HOME:
                drawHomePage();
                break;
            case PAGE_RECORDS:
                drawRecordsPage();
                break;
            case PAGE_ADD:
                drawAddPage();
                break;
            case PAGE_CHART:
            default:
                drawChartPage();
                break;
            }
            drawStatusBar();
            g_blockInput = 0;
            if (g_confirmOpen)
                drawConfirmDialog();

            // 點在輸入框以外的地方，取消輸入焦點
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !g_clickedBox && !g_confirmOpen)
                g_focus = NULL;
        }

        SetMouseCursor(g_wantIbeam ? MOUSE_CURSOR_IBEAM :
                       (g_wantHand ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT));
        EndDrawing();
    }

    if (ready)
        appClose();
    unloadFonts();
    CloseWindow();
    return ready ? 0 : 1;
}
