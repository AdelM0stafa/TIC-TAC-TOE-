#include "match.h"

int failures = 0;
int total = 0;

void check(bool condition, const std::string& name)
{
    ++total;
    if (!condition)
    {
        ++failures;
        std::cout << "FAILED: " << name << '\n';
    }
}

// Builds a board from 9 characters, for example "XXX OO   ".
Board make(const std::string& cells)
{
    Board board;
    for (int i = 0; i < CELLS; ++i)
        board.place(i, cells[i]);      // spaces are rejected, so stay empty
    return board;
}

// Tries every possible opponent move; true if the computer never loses.
bool neverLoses(const Board& board, Strategy* strategy, char me, bool myTurn)
{
    if (board.hasWon(otherSymbol(me)))
        return false;
    if (board.hasWon(me) || board.isFull())
        return true;

    if (myTurn)
    {
        Board next = board;
        next.place(strategy->chooseMove(board, me), me);
        return neverLoses(next, strategy, me, false);
    }
    for (int i = 0; i < CELLS; ++i)
    {
        Board next = board;
        if (next.place(i, otherSymbol(me)) && !neverLoses(next, strategy, me, true))
            return false;
    }
    return true;
}

int main()
{
    // All 8 winning lines, for both symbols
    const std::string wins[8] = {
        "XXX      ", "   XXX   ", "      XXX",
        "X  X  X  ", " X  X  X ", "  X  X  X",
        "X   X   X", "  X X X  "
    };
    for (int i = 0; i < 8; ++i)
    {
        std::string line = "line ";
        line += static_cast<char>('1' + i);
        check(make(wins[i]).hasWon('X'), "X wins " + line);
        check(!make(wins[i]).hasWon('O'), "O does not win " + line);
        std::string forO = wins[i];
        for (int j = 0; j < CELLS; ++j)
            if (forO[j] == 'X')
                forO[j] = 'O';
        check(make(forO).hasWon('O'), "O wins " + line);
    }

    // Draw and unfinished game
    Board draw = make("XOXXOOOXX");
    check(draw.isFull() && !draw.hasWon('X') && !draw.hasWon('O'), "draw");
    Board open = make("XO       ");
    check(!open.isFull() && !open.hasWon('X') && !open.hasWon('O'), "game not over");

    // Invalid moves and reset
    Board board;
    check(board.place(4, 'X'), "valid move");
    check(!board.place(4, 'O'), "occupied cell rejected");
    check(!board.place(-1, 'O') && !board.place(9, 'O'), "outside board rejected");
    check(!board.place(0, 'Z'), "wrong symbol rejected");
    bool thrown = false;
    try { board.get(9); }
    catch (const std::out_of_range&) { thrown = true; }
    check(thrown, "get throws out_of_range");
    board.reset();
    check(board.isFree(4), "reset clears the board");

    // Computer strategies
    RandomStrategy easy;
    MediumStrategy medium;
    MinimaxStrategy hard;
    check(make("XO       ").isFree(easy.chooseMove(make("XO       "), 'X')), "easy picks a free cell");
    check(medium.chooseMove(make("OO XX    "), 'X') == 5, "medium wins before blocking");
    check(medium.chooseMove(make("OO X     "), 'X') == 2, "medium blocks");
    check(hard.chooseMove(make("OO X     "), 'X') == 2, "hard blocks");
    check(neverLoses(Board(), &hard, 'X', true), "hard never loses when it starts");
    check(neverLoses(Board(), &hard, 'O', false), "hard never loses when second");

    // GUI turn management
    ClickPlayer one("Player 1", 'X');
    ClickPlayer two("Player 2", 'O');
    Match match;
    match.start(&one, &two);
    check(!match.step(), "no click, no move");
    one.click(0);
    check(match.step() && match.current() == &two, "turn passes after a move");
    two.click(0);
    check(!match.step() && match.current() == &two, "occupied cell keeps the turn");
    const int moves[4] = {3, 1, 4, 2};
    for (int i = 0; i < 4; ++i)
    {
        ClickPlayer& player = (i % 2 == 0) ? two : one;
        player.click(moves[i]);
        match.step();
    }
    check(match.state() == State::XWins, "match reports the winner");
    two.click(5);
    check(!match.step(), "no moves after the round ends");

    std::cout << total - failures << " / " << total << " tests passed\n";
    return failures == 0 ? 0 : 1;
}
