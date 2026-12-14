// Tic-Tac-Toe with a modern, animated Windows GUI (Win32 + GDI+).
// Build: clang++ -std=c++17 gui.cpp -o xo_gui.exe -mwindows -static -lgdiplus -lgdi32
//
// Only the window code changed: match.h and game.h are used exactly as before.
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <windows.h>
#include <gdiplus.h>
#include "match.h"

namespace G = Gdiplus;

// ------------------------------------------------------------- Layout
const int WIN_W = 440;
const int WIN_H = 740;

const int BOARD_X = 68;
const int BOARD_Y = 292;
const int CELL_SIZE = 96;
const int CELL_GAP = 8;

const UINT_PTR COMPUTER_TIMER = 1;
const UINT_PTR FRAME_TIMER = 2;

// ------------------------------------------------------------- Helpers
static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static float easeOut(float t)
{
    t = clampf(t, 0.0f, 1.0f);
    return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}

static void approach(float& value, float target, float speed)
{
    value += (target - value) * speed;
    if (std::fabs(target - value) < 0.002f)
        value = target;
}

static G::Color mix(G::Color a, G::Color b, float t)
{
    t = clampf(t, 0.0f, 1.0f);
    return G::Color(
        static_cast<BYTE>(a.GetA() + (b.GetA() - a.GetA()) * t),
        static_cast<BYTE>(a.GetR() + (b.GetR() - a.GetR()) * t),
        static_cast<BYTE>(a.GetG() + (b.GetG() - a.GetG()) * t),
        static_cast<BYTE>(a.GetB() + (b.GetB() - a.GetB()) * t));
}

static G::Color withAlpha(G::Color c, float alpha)
{
    return G::Color(static_cast<BYTE>(clampf(alpha, 0.0f, 255.0f)),
                    c.GetR(), c.GetG(), c.GetB());
}

static std::wstring wide(const std::string& s)
{
    return std::wstring(s.begin(), s.end());   // names and labels are ASCII
}

static void roundPath(G::GraphicsPath& p, float x, float y, float w, float h, float r)
{
    float d = 2 * r;
    p.AddArc(x, y, d, d, 180, 90);
    p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
}

static void fillRound(G::Graphics& g, const G::Brush& brush,
                      float x, float y, float w, float h, float r)
{
    G::GraphicsPath path;
    roundPath(path, x, y, w, h, r);
    g.FillPath(&brush, &path);
}

static void strokeRound(G::Graphics& g, const G::Pen& pen,
                        float x, float y, float w, float h, float r)
{
    G::GraphicsPath path;
    roundPath(path, x, y, w, h, r);
    g.DrawPath(&pen, &path);
}

static void glow(G::Graphics& g, float cx, float cy, float radius, G::Color color)
{
    G::GraphicsPath path;
    path.AddEllipse(cx - radius, cy - radius, 2 * radius, 2 * radius);
    G::PathGradientBrush brush(&path);
    brush.SetCenterColor(color);
    G::Color edge(0, color.GetR(), color.GetG(), color.GetB());
    int count = 1;
    brush.SetSurroundColors(&edge, &count);
    g.FillPath(&brush, &path);
}

static void drawText(G::Graphics& g, const std::wstring& s, float x, float y,
                     float w, float h, float size, int style, G::Color color,
                     G::StringAlignment align = G::StringAlignmentCenter)
{
    G::FontFamily family(L"Segoe UI");
    G::Font font(&family, size, style, G::UnitPixel);
    G::StringFormat format;
    format.SetAlignment(align);
    format.SetLineAlignment(G::StringAlignmentCenter);
    G::SolidBrush brush(color);
    g.DrawString(s.c_str(), -1, &font, G::RectF(x, y, w, h), &format, &brush);
}

static float textWidth(G::Graphics& g, const std::wstring& s, float size, int style)
{
    G::FontFamily family(L"Segoe UI");
    G::Font font(&family, size, style, G::UnitPixel);
    G::RectF box;
    g.MeasureString(s.c_str(), -1, &font, G::PointF(0, 0), &box);
    return box.Width;
}

// ------------------------------------------------------------- Palette
static const G::Color COLOR_X(255, 96, 165, 250);
static const G::Color COLOR_O(255, 251, 113, 133);
static const G::Color COLOR_TEXT(255, 236, 239, 255);
static const G::Color COLOR_MUTED(255, 150, 157, 190);
static const G::Color COLOR_GOLD(255, 255, 208, 96);
static const G::Color ACCENT_A(255, 99, 102, 241);
static const G::Color ACCENT_B(255, 139, 92, 246);

static G::Color symbolColor(char symbol)
{
    return symbol == 'X' ? COLOR_X : COLOR_O;
}

// -------------------------------------------------- Segmented selector
struct Segmented
{
    const wchar_t* label;
    const wchar_t* items[3];
    int count;
    int sel;
    float pos;          // animated position of the highlight (in items)
    float hover[3];
};

// What is under the mouse.
struct Hit
{
    int kind = 0;       // 0 nothing, 1 segment item, 2 board cell, 3 button
    int a = -1;
    int b = -1;
    bool operator==(const Hit& o) const { return kind == o.kind && a == o.a && b == o.b; }
};

static RECT rc(int x, int y, int w, int h)
{
    RECT r = {x, y, x + w, y + h};
    return r;
}

static RECT segBounds(int row)   { return rc(150, 76 + row * 41, 254, 32); }
static RECT cellRect(int i)      { return rc(BOARD_X + (i % 3) * (CELL_SIZE + CELL_GAP),
                                             BOARD_Y + (i / 3) * (CELL_SIZE + CELL_GAP),
                                             CELL_SIZE, CELL_SIZE); }
static RECT buttonRect(int i)    { return rc(20 + i * 208, 684, 192, 38); }

class TicTacToeWindow
{
private:
    HWND mWindow = nullptr;

    RandomStrategy mEasy;
    MediumStrategy mMedium;
    MinimaxStrategy mHard;

    ClickPlayer mOne{"Player 1", 'X'};
    ClickPlayer mTwo{"Player 2", 'O'};
    ComputerPlayer mComputer{'O', &mHard};
    Match mMatch;

    int mScoreOne = 0;
    int mScoreTwo = 0;
    int mDraws = 0;

    // Interface state
    Segmented mSeg[4];
    float mLevelEnable = 1.0f;
    float mCellHover[CELLS] = {};
    float mBtnHover[2] = {0, 0};
    char mMarkSeen[CELLS];
    ULONGLONG mMarkStart[CELLS] = {};
    ULONGLONG mScoreTime[3] = {0, 0, 0};

    bool mHasWin = false;
    int mWinLine[3] = {0, 0, 0};
    ULONGLONG mWinStart = 0;

    std::string mStatusShown;
    ULONGLONG mStatusStart = 0;

    POINT mMouse = {0, 0};
    bool mInside = false;
    Hit mHot;
    Hit mPressed;

    // ------------------------------------------------------ Game logic
    bool vsComputer() const { return mSeg[0].sel == 1; }

    void initInterface()
    {
        mSeg[0] = {L"Mode",        {L"Two Players", L"vs Computer", nullptr}, 2, 1, 1.0f, {0, 0, 0}};
        mSeg[1] = {L"Difficulty",  {L"Easy", L"Medium", L"Hard"},             3, 2, 2.0f, {0, 0, 0}};
        mSeg[2] = {L"Your symbol", {L"X", L"O", nullptr},                     2, 0, 0.0f, {0, 0, 0}};
        mSeg[3] = {L"Moves first", {L"Player 1", L"Opponent", nullptr},       2, 0, 0.0f, {0, 0, 0}};
        for (int i = 0; i < CELLS; ++i)
            mMarkSeen[i] = ' ';
    }

    void newRound()
    {
        KillTimer(mWindow, COMPUTER_TIMER);

        char symbol = (mSeg[2].sel == 0) ? 'X' : 'O';
        Strategy* strategy = &mHard;
        if (mSeg[1].sel == 0)
            strategy = &mEasy;
        else if (mSeg[1].sel == 1)
            strategy = &mMedium;

        mOne = ClickPlayer("Player 1", symbol);
        mTwo = ClickPlayer("Player 2", otherSymbol(symbol));
        mComputer = ComputerPlayer(otherSymbol(symbol), strategy);

        Player* opponent = &mTwo;
        if (vsComputer())
            opponent = &mComputer;

        if (mSeg[3].sel == 0)
            mMatch.start(&mOne, opponent);
        else
            mMatch.start(opponent, &mOne);

        scheduleComputer();
    }

    void resetScore()
    {
        mScoreOne = 0;
        mScoreTwo = 0;
        mDraws = 0;
        ULONGLONG now = GetTickCount64();
        for (int i = 0; i < 3; ++i)
            mScoreTime[i] = now;
    }

    bool computerTurn() const
    {
        return mMatch.state() == State::Playing && mMatch.current() == &mComputer;
    }

    // A short delay makes the computer's move visible.
    void scheduleComputer()
    {
        if (computerTurn())
            SetTimer(mWindow, COMPUTER_TIMER, 600, nullptr);
    }

    // Makes one move and updates the score if the round ended.
    void playStep()
    {
        if (!mMatch.step())
            return;

        State state = mMatch.state();
        ULONGLONG now = GetTickCount64();
        if (state == State::Draw)
        {
            ++mDraws;
            mScoreTime[1] = now;
        }
        else if (state != State::Playing)
        {
            if (mMatch.current() == &mOne)
            {
                ++mScoreOne;
                mScoreTime[0] = now;
            }
            else
            {
                ++mScoreTwo;
                mScoreTime[2] = now;
            }
        }
        scheduleComputer();
    }

    bool cellClickable(int cell) const
    {
        return mMatch.state() == State::Playing && !computerTurn() &&
               mMatch.board().isFree(cell);
    }

    void clickCell(int cell)
    {
        if (!cellClickable(cell))
            return;
        if (mMatch.current() == &mOne)
            mOne.click(cell);
        else
            mTwo.click(cell);
        playStep();
    }

    void selectItem(int row, int item)
    {
        if (row == 1 && !vsComputer())
            return;                      // difficulty is disabled in PvP
        if (mSeg[row].sel == item)
            return;
        mSeg[row].sel = item;
        resetScore();                    // different settings: start counting again
        newRound();
    }

    void pressButton(int index)
    {
        if (index == 0)
            newRound();
        else
            resetScore();
    }

    std::string statusText() const
    {
        State state = mMatch.state();
        if (state == State::Draw)
            return "It's a draw!";

        Player* player = mMatch.current();
        std::string symbol = std::string(" (") + player->getSymbol() + ")";
        bool you = vsComputer() && player == &mOne;

        if (state == State::Playing)
        {
            if (computerTurn())
                return "Computer is thinking";
            return (you ? std::string("Your turn") : player->getName() + "'s turn") + symbol;
        }
        return (you ? std::string("You win!") : player->getName() + " wins!") + symbol;
    }

    // ----------------------------------------------------- Interaction
    Hit hitTest(POINT p) const
    {
        Hit hit;
        for (int row = 0; row < 4; ++row)
        {
            RECT b = segBounds(row);
            if (PtInRect(&b, p))
            {
                if (row == 1 && !vsComputer())
                    return hit;
                hit.kind = 1;
                hit.a = row;
                hit.b = (p.x - b.left) * mSeg[row].count / (b.right - b.left);
                return hit;
            }
        }
        for (int i = 0; i < CELLS; ++i)
        {
            RECT r = cellRect(i);
            if (PtInRect(&r, p))
            {
                hit.kind = 2;
                hit.a = i;
                return hit;
            }
        }
        for (int i = 0; i < 2; ++i)
        {
            RECT r = buttonRect(i);
            if (PtInRect(&r, p))
            {
                hit.kind = 3;
                hit.a = i;
                return hit;
            }
        }
        return hit;
    }

    bool hotIsClickable() const
    {
        if (mHot.kind == 1 || mHot.kind == 3)
            return true;
        return mHot.kind == 2 && cellClickable(mHot.a);
    }

    void onMouseMove(int x, int y)
    {
        mMouse.x = x;
        mMouse.y = y;
        if (!mInside)
        {
            mInside = true;
            TRACKMOUSEEVENT track = {sizeof(track), TME_LEAVE, mWindow, 0};
            TrackMouseEvent(&track);
        }
    }

    void onLeftDown(int x, int y)
    {
        POINT p = {x, y};
        Hit hit = hitTest(p);
        if (hit.kind == 1)
            selectItem(hit.a, hit.b);
        else if (hit.kind == 2)
            clickCell(hit.a);
        else if (hit.kind == 3)
        {
            mPressed = hit;
            SetCapture(mWindow);
        }
    }

    void onLeftUp(int x, int y)
    {
        if (mPressed.kind == 3)
        {
            ReleaseCapture();
            POINT p = {x, y};
            if (hitTest(p) == mPressed)
                pressButton(mPressed.a);
        }
        mPressed = Hit();
    }

    // ------------------------------------------------------- Animation
    void findWinLine()
    {
        const int lines[8][3] = {
            {0, 1, 2}, {3, 4, 5}, {6, 7, 8},
            {0, 3, 6}, {1, 4, 7}, {2, 5, 8},
            {0, 4, 8}, {2, 4, 6}
        };
        char winner = mMatch.current()->getSymbol();
        const Board& board = mMatch.board();
        for (int i = 0; i < 8; ++i)
        {
            if (board.get(lines[i][0]) == winner && board.get(lines[i][1]) == winner &&
                board.get(lines[i][2]) == winner)
            {
                for (int k = 0; k < 3; ++k)
                    mWinLine[k] = lines[i][k];
                return;
            }
        }
    }

    void update()
    {
        ULONGLONG now = GetTickCount64();
        const Board& board = mMatch.board();

        for (int i = 0; i < CELLS; ++i)
        {
            char mark = board.get(i);
            if (mark != mMarkSeen[i])
            {
                mMarkSeen[i] = mark;
                mMarkStart[i] = (mark == ' ') ? 0 : now;
            }
        }

        State state = mMatch.state();
        bool won = (state == State::XWins || state == State::OWins);
        if (won && !mHasWin)
        {
            mHasWin = true;
            mWinStart = now;
            findWinLine();
        }
        else if (!won)
            mHasWin = false;

        std::string status = statusText();
        if (status != mStatusShown)
        {
            mStatusShown = status;
            mStatusStart = now;
        }

        mHot = mInside ? hitTest(mMouse) : Hit();

        for (int i = 0; i < CELLS; ++i)
        {
            bool target = mHot.kind == 2 && mHot.a == i && cellClickable(i);
            approach(mCellHover[i], target ? 1.0f : 0.0f, 0.25f);
        }
        for (int r = 0; r < 4; ++r)
        {
            for (int j = 0; j < mSeg[r].count; ++j)
            {
                bool target = mHot.kind == 1 && mHot.a == r && mHot.b == j;
                approach(mSeg[r].hover[j], target ? 1.0f : 0.0f, 0.25f);
            }
            approach(mSeg[r].pos, static_cast<float>(mSeg[r].sel), 0.22f);
        }
        approach(mLevelEnable, vsComputer() ? 1.0f : 0.0f, 0.2f);
        for (int i = 0; i < 2; ++i)
        {
            bool target = mHot.kind == 3 && mHot.a == i;
            approach(mBtnHover[i], target ? 1.0f : 0.0f, 0.25f);
        }
    }

    // --------------------------------------------------------- Drawing
    static void drawMark(G::Graphics& g, float cx, float cy, char mark,
                         float progress, float alpha)
    {
        if (progress <= 0.0f)
            return;
        const float s = 24.0f;
        G::Color color = withAlpha(symbolColor(mark), alpha);

        for (int pass = 0; pass < 2; ++pass)
        {
            G::Color c = (pass == 0) ? withAlpha(color, alpha * 0.22f) : color;
            G::Pen pen(c, pass == 0 ? 20.0f : 10.0f);
            pen.SetStartCap(G::LineCapRound);
            pen.SetEndCap(G::LineCapRound);

            if (mark == 'X')
            {
                float p1 = clampf(progress * 2.0f, 0.0f, 1.0f);
                float p2 = clampf(progress * 2.0f - 1.0f, 0.0f, 1.0f);
                if (p1 > 0.0f)
                    g.DrawLine(&pen, cx - s, cy - s, cx - s + 2 * s * p1, cy - s + 2 * s * p1);
                if (p2 > 0.0f)
                    g.DrawLine(&pen, cx + s, cy - s, cx + s - 2 * s * p2, cy - s + 2 * s * p2);
            }
            else
            {
                g.DrawArc(&pen, cx - s - 2, cy - s - 2, 2 * s + 4, 2 * s + 4,
                          -90.0f, 360.0f * progress);
            }
        }
    }

    void drawBackground(G::Graphics& g, ULONGLONG now)
    {
        G::LinearGradientBrush bg(G::Point(0, 0), G::Point(0, WIN_H),
                                  G::Color(255, 14, 17, 33), G::Color(255, 34, 24, 60));
        g.FillRectangle(&bg, 0, 0, WIN_W, WIN_H);

        float t = static_cast<float>(now) / 1000.0f;
        glow(g, 90 + 50 * std::sin(t * 0.5f), 150 + 40 * std::cos(t * 0.4f), 240,
             G::Color(70, 99, 102, 241));
        glow(g, 360 + 50 * std::cos(t * 0.45f), 520 + 50 * std::sin(t * 0.35f), 260,
             G::Color(55, 236, 72, 153));
    }

    void drawTitle(G::Graphics& g)
    {
        G::FontFamily family(L"Segoe UI");
        G::Font font(&family, 32.0f, G::FontStyleBold, G::UnitPixel);
        G::StringFormat format;
        format.SetAlignment(G::StringAlignmentCenter);
        format.SetLineAlignment(G::StringAlignmentCenter);
        G::LinearGradientBrush brush(G::PointF(100, 0), G::PointF(340, 0), COLOR_X, COLOR_O);
        g.DrawString(L"TIC  TAC  TOE", -1, &font, G::RectF(0, 8, WIN_W, 50), &format, &brush);
    }

    void drawSettings(G::Graphics& g)
    {
        G::SolidBrush cardFill(G::Color(16, 255, 255, 255));
        G::Pen cardBorder(G::Color(30, 255, 255, 255), 1.0f);
        fillRound(g, cardFill, 20, 64, 400, 176, 16);
        strokeRound(g, cardBorder, 20, 64, 400, 176, 16);

        G::SolidBrush trackFill(G::Color(90, 0, 0, 0));

        for (int r = 0; r < 4; ++r)
        {
            const Segmented& seg = mSeg[r];
            RECT b = segBounds(r);
            float enable = (r == 1) ? mLevelEnable : 1.0f;
            float dim = 0.4f + 0.6f * enable;
            float top = static_cast<float>(b.top);
            float left = static_cast<float>(b.left);

            drawText(g, seg.label, 38, top, 110, 32, 14.0f, G::FontStyleRegular,
                     withAlpha(COLOR_MUTED, 255 * dim), G::StringAlignmentNear);

            fillRound(g, trackFill, left, top, 254, 32, 10);

            float itemWidth = 254.0f / seg.count;
            float ix = left + seg.pos * itemWidth + 3;
            G::RectF indicator(ix, top + 3, itemWidth - 6, 26);
            G::LinearGradientBrush fill(indicator,
                withAlpha(ACCENT_A, 255 * dim), withAlpha(ACCENT_B, 255 * dim),
                G::LinearGradientModeHorizontal);
            fillRound(g, fill, indicator.X, indicator.Y, indicator.Width, indicator.Height, 8);

            for (int j = 0; j < seg.count; ++j)
            {
                float weight = clampf(1.0f - std::fabs(seg.pos - j), 0.0f, 1.0f);
                G::Color color = mix(COLOR_MUTED, COLOR_TEXT, weight);
                color = mix(color, COLOR_TEXT, seg.hover[j] * 0.6f * (1.0f - weight));
                color = withAlpha(color, 255 * dim);
                drawText(g, seg.items[j], left + j * itemWidth, top, itemWidth, 32, 13.5f,
                         weight > 0.5f ? G::FontStyleBold : G::FontStyleRegular, color);
            }
        }
    }

    void drawStatus(G::Graphics& g, ULONGLONG now)
    {
        State state = mMatch.state();
        G::Color color = COLOR_TEXT;
        if (state == State::XWins || state == State::OWins)
            color = COLOR_GOLD;
        else if (state == State::Draw)
            color = COLOR_MUTED;

        float t = easeOut((now - mStatusStart) / 300.0f);
        float dy = (1.0f - t) * 10.0f;
        const float size = 19.0f;
        std::wstring text = wide(mStatusShown);
        bool thinking = computerTurn();

        float width = textWidth(g, text, size, G::FontStyleBold);
        float total = width + (thinking ? 36.0f : 0.0f);
        float x0 = WIN_W / 2.0f - total / 2.0f;
        drawText(g, text, x0, 246 + dy, width + 6, 36, size, G::FontStyleBold,
                 withAlpha(color, 255 * t), G::StringAlignmentNear);

        if (thinking)
        {
            for (int k = 0; k < 3; ++k)
            {
                float v = 0.5f + 0.5f * std::sin(now / 180.0f - k * 0.9f);
                G::SolidBrush dot(withAlpha(COLOR_TEXT, 255 * (0.25f + 0.75f * v)));
                float cx = x0 + width + 14 + k * 10;
                g.FillEllipse(&dot, cx - 3, 264 + dy - 3 - 2 * v, 6.0f, 6.0f);
            }
        }
    }

    void drawBoard(G::Graphics& g, ULONGLONG now)
    {
        const Board& board = mMatch.board();
        State state = mMatch.state();
        bool won = mHasWin;
        G::Color winColor = (state == State::XWins) ? COLOR_X : COLOR_O;

        for (int i = 0; i < CELLS; ++i)
        {
            RECT r = cellRect(i);
            float x = static_cast<float>(r.left);
            float y = static_cast<float>(r.top);
            float cx = x + CELL_SIZE / 2.0f;
            float cy = y + CELL_SIZE / 2.0f;
            float hover = mCellHover[i];

            bool inLine = won && (i == mWinLine[0] || i == mWinLine[1] || i == mWinLine[2]);

            G::SolidBrush fill(G::Color(static_cast<BYTE>(18 + 26 * hover), 255, 255, 255));
            fillRound(g, fill, x, y, CELL_SIZE, CELL_SIZE, 16);

            if (inLine)
            {
                float since = (now - mWinStart) / 1000.0f;
                float pulse = 0.5f + 0.5f * std::sin(since * 5.0f);
                G::SolidBrush win(withAlpha(winColor, 40 + 40 * pulse));
                fillRound(g, win, x, y, CELL_SIZE, CELL_SIZE, 16);
            }

            G::Pen border(G::Color(static_cast<BYTE>(30 + 70 * hover), 255, 255, 255), 1.0f);
            strokeRound(g, border, x, y, CELL_SIZE, CELL_SIZE, 16);

            char mark = board.get(i);
            if (mark != ' ')
            {
                float p = easeOut((now - mMarkStart[i]) / 380.0f);
                drawMark(g, cx, cy, mark, p, 255.0f);
            }
            else if (hover > 0.01f)
            {
                // A faint preview of the move the current player is about to make.
                drawMark(g, cx, cy, mMatch.current()->getSymbol(), 1.0f, 70.0f * hover);
            }
        }

        if (won)
        {
            float p = easeOut((now - mWinStart - 350) / 500.0f);
            if (p > 0.0f)
            {
                RECT a = cellRect(mWinLine[0]);
                RECT c = cellRect(mWinLine[2]);
                float ax = a.left + CELL_SIZE / 2.0f, ay = a.top + CELL_SIZE / 2.0f;
                float cx = c.left + CELL_SIZE / 2.0f, cy = c.top + CELL_SIZE / 2.0f;
                for (int pass = 0; pass < 2; ++pass)
                {
                    G::Pen pen(pass == 0 ? G::Color(60, 255, 255, 255) : G::Color(235, 255, 255, 255),
                               pass == 0 ? 20.0f : 7.0f);
                    pen.SetStartCap(G::LineCapRound);
                    pen.SetEndCap(G::LineCapRound);
                    g.DrawLine(&pen, ax, ay, ax + (cx - ax) * p, ay + (cy - ay) * p);
                }
            }
        }
    }

    void drawScores(G::Graphics& g, ULONGLONG now)
    {
        bool pvc = vsComputer();
        char symbolOne = mOne.getSymbol();
        char symbolTwo = otherSymbol(symbolOne);

        std::wstring names[3] = {
            std::wstring(pvc ? L"YOU" : L"PLAYER 1") + L"  \u00B7  " + wide(std::string(1, symbolOne)),
            L"DRAWS",
            std::wstring(pvc ? L"COMPUTER" : L"PLAYER 2") + L"  \u00B7  " + wide(std::string(1, symbolTwo))
        };
        int values[3] = {mScoreOne, mDraws, mScoreTwo};

        bool playing = mMatch.state() == State::Playing;
        int active = -1;
        if (playing)
            active = (mMatch.current() == &mOne) ? 0 : 2;

        for (int i = 0; i < 3; ++i)
        {
            float x = 20.0f + i * 138.0f;
            float y = 612.0f;
            G::SolidBrush fill(G::Color(18, 255, 255, 255));
            fillRound(g, fill, x, y, 124, 56, 14);

            G::Color edge = G::Color(30, 255, 255, 255);
            if (i == active)
            {
                float pulse = 0.5f + 0.5f * std::sin(now / 300.0f);
                edge = withAlpha(symbolColor(i == 0 ? symbolOne : symbolTwo), 120 + 110 * pulse);
            }
            G::Pen border(edge, i == active ? 2.0f : 1.0f);
            strokeRound(g, border, x, y, 124, 56, 14);

            drawText(g, names[i], x, y + 4, 124, 18, 10.5f, G::FontStyleBold, COLOR_MUTED);

            float pop = 1.0f - easeOut((now - mScoreTime[i]) / 450.0f);
            float size = 26.0f * (1.0f + 0.45f * pop);
            G::Color numberColor = mix(COLOR_TEXT, COLOR_GOLD, pop);
            drawText(g, std::to_wstring(values[i]), x, y + 20, 124, 34, size,
                     G::FontStyleBold, numberColor);
        }
    }

    void drawButtons(G::Graphics& g)
    {
        const wchar_t* labels[2] = {L"New Round", L"Reset Score"};
        for (int i = 0; i < 2; ++i)
        {
            RECT r = buttonRect(i);
            float hover = mBtnHover[i];
            bool down = mPressed.kind == 3 && mPressed.a == i && mHot == mPressed;
            float x = static_cast<float>(r.left);
            float y = r.top - hover * 2.0f + (down ? 3.0f : 0.0f);
            float w = static_cast<float>(r.right - r.left);
            float h = static_cast<float>(r.bottom - r.top);

            if (i == 0)
            {
                G::SolidBrush shadow(withAlpha(ACCENT_B, 70 * hover));
                fillRound(g, shadow, x, y + 5, w, h, 12);
                G::Color a = mix(ACCENT_A, COLOR_TEXT, hover * 0.18f);
                G::Color b = mix(ACCENT_B, COLOR_TEXT, hover * 0.18f);
                G::LinearGradientBrush fill(G::RectF(x, y, w, h), a, b,
                                            G::LinearGradientModeHorizontal);
                fillRound(g, fill, x, y, w, h, 12);
            }
            else
            {
                G::SolidBrush fill(G::Color(static_cast<BYTE>(16 + 30 * hover), 255, 255, 255));
                fillRound(g, fill, x, y, w, h, 12);
                G::Pen border(G::Color(static_cast<BYTE>(60 + 80 * hover), 255, 255, 255), 1.0f);
                strokeRound(g, border, x, y, w, h, 12);
            }
            drawText(g, labels[i], x, y, w, h, 15.0f, G::FontStyleBold, COLOR_TEXT);
        }
    }

    void paint()
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(mWindow, &ps);

        // Draw everything off-screen first, so there is no flicker.
        HDC memory = CreateCompatibleDC(dc);
        HBITMAP bitmap = CreateCompatibleBitmap(dc, WIN_W, WIN_H);
        HGDIOBJ oldBitmap = SelectObject(memory, bitmap);
        {
            G::Graphics g(memory);
            g.SetSmoothingMode(G::SmoothingModeAntiAlias);
            g.SetTextRenderingHint(G::TextRenderingHintAntiAlias);

            ULONGLONG now = GetTickCount64();
            drawBackground(g, now);
            drawTitle(g);
            drawSettings(g);
            drawStatus(g, now);
            drawBoard(g, now);
            drawScores(g, now);
            drawButtons(g);
        }
        BitBlt(dc, 0, 0, WIN_W, WIN_H, memory, 0, 0, SRCCOPY);

        SelectObject(memory, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(memory);
        EndPaint(mWindow, &ps);
    }

    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_CREATE:
            initInterface();
            newRound();
            SetTimer(mWindow, FRAME_TIMER, 16, nullptr);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEMOVE:
            onMouseMove(static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)));
            return 0;
        case WM_MOUSELEAVE:
            mInside = false;
            return 0;
        case WM_LBUTTONDOWN:
            onLeftDown(static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)));
            return 0;
        case WM_LBUTTONUP:
            onLeftUp(static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)));
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT)
            {
                SetCursor(LoadCursor(nullptr, hotIsClickable() ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_TIMER:
            if (wParam == COMPUTER_TIMER)
            {
                KillTimer(mWindow, COMPUTER_TIMER);
                playStep();
            }
            else
            {
                update();
                InvalidateRect(mWindow, nullptr, FALSE);
            }
            return 0;
        case WM_PAINT:
            paint();
            return 0;
        case WM_DESTROY:
            KillTimer(mWindow, FRAME_TIMER);
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcA(mWindow, message, wParam, lParam);
    }

    // Windows calls this function; it forwards the message to the object.
    static LRESULT CALLBACK windowProc(HWND window, UINT message,
                                       WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_NCCREATE)
        {
            CREATESTRUCTA* info = reinterpret_cast<CREATESTRUCTA*>(lParam);
            TicTacToeWindow* self = static_cast<TicTacToeWindow*>(info->lpCreateParams);
            self->mWindow = window;
            SetWindowLongPtrA(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        TicTacToeWindow* self = reinterpret_cast<TicTacToeWindow*>(
            GetWindowLongPtrA(window, GWLP_USERDATA));
        if (self)
            return self->handle(message, wParam, lParam);
        return DefWindowProcA(window, message, wParam, lParam);
    }

public:
    int run(HINSTANCE instance, int show)
    {
        G::GdiplusStartupInput startup;
        ULONG_PTR token = 0;
        G::GdiplusStartup(&token, &startup, nullptr);

        WNDCLASSA type = {};
        type.lpfnWndProc = windowProc;
        type.hInstance = instance;
        type.lpszClassName = "TicTacToe";
        type.hCursor = LoadCursor(nullptr, IDC_ARROW);
        type.hbrBackground = nullptr;       // we paint the whole window ourselves
        RegisterClassA(&type);

        // Size of the drawing area, without the title bar and borders
        DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        RECT size = {0, 0, WIN_W, WIN_H};
        AdjustWindowRect(&size, style, FALSE);

        CreateWindowExA(0, "TicTacToe", "Tic-Tac-Toe", style,
            CW_USEDEFAULT, CW_USEDEFAULT, size.right - size.left, size.bottom - size.top,
            nullptr, nullptr, instance, this);
        ShowWindow(mWindow, show);

        MSG message;
        while (GetMessageA(&message, nullptr, 0, 0) > 0)
        {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }

        G::GdiplusShutdown(token);
        return static_cast<int>(message.wParam);
    }
};

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show)
{
    TicTacToeWindow window;
    return window.run(instance, show);
}
