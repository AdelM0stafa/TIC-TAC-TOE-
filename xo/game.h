// Tic-Tac-Toe classes. Include this file once in each program.
#pragma once
#include <iostream>
#include <stdexcept>
#include <string>

const int CELLS = 9;

enum class Result { XWins, OWins, Draw, Quit };

// Reads one word and returns its first character.
// Returns 'q' if the input stream is closed.
char readChoice()
{
    std::string word;
    if (!(std::cin >> word))
        return 'q';
    if (word.size() != 1)
        return '?';          // more than one character: invalid
    return word[0];
}

char otherSymbol(char symbol)
{
    return (symbol == 'X') ? 'O' : 'X';
}

// ---------------------------------------------------------------- Board
class Board
{
private:
    char mCells[CELLS];

public:
    Board() { reset(); }

    void reset()
    {
        for (int i = 0; i < CELLS; ++i)
            mCells[i] = ' ';
    }

    // Read one cell. Throws if the index is outside the board.
    char get(int index) const
    {
        if (index < 0 || index >= CELLS)
            throw std::out_of_range("Cell index out of bounds");
        return mCells[index];
    }

    bool isFree(int index) const
    {
        return index >= 0 && index < CELLS && mCells[index] == ' ';
    }

    // The only way to change a cell: invalid moves are rejected.
    bool place(int index, char symbol)
    {
        if (!isFree(index) || (symbol != 'X' && symbol != 'O'))
            return false;
        mCells[index] = symbol;
        return true;
    }

    bool hasWon(char symbol) const
    {
        const int lines[8][3] = {
            {0, 1, 2}, {3, 4, 5}, {6, 7, 8},   // rows
            {0, 3, 6}, {1, 4, 7}, {2, 5, 8},   // columns
            {0, 4, 8}, {2, 4, 6}               // diagonals
        };
        for (int i = 0; i < 8; ++i)
            if (mCells[lines[i][0]] == symbol &&
                mCells[lines[i][1]] == symbol &&
                mCells[lines[i][2]] == symbol)
                return true;
        return false;
    }

    bool isFull() const
    {
        for (int i = 0; i < CELLS; ++i)
            if (mCells[i] == ' ')
                return false;
        return true;
    }
};

// Free cells are shown as their number (1-9).
std::ostream& operator<<(std::ostream& os, const Board& board)
{
    os << '\n';
    for (int i = 0; i < CELLS; ++i)
    {
        char shown = board.isFree(i) ? static_cast<char>('1' + i) : board.get(i);
        os << ' ' << shown << ' ';
        if (i % 3 != 2)
            os << '|';
        else if (i != CELLS - 1)
            os << "\n---+---+---\n";
    }
    return os << "\n\n";
}

// ----------------------------------------------------------- Strategies
// Interface: every difficulty level must implement chooseMove.
class Strategy
{
public:
    virtual int chooseMove(const Board& board, char me) = 0;
    virtual ~Strategy() = default;
};

// Easy: a random free cell.
class RandomStrategy : public Strategy
{
private:
    // Simple pseudo-random generator: the state persists between calls,
    // and unsigned overflow wraps around safely.
    static unsigned int nextRandom(unsigned int mix)
    {
        static unsigned int state = 12345u;
        state = state * 1103515245u + 12345u + mix;
        return state / 65536u;
    }

public:
    int chooseMove(const Board& board, char me) override
    {
        (void)me;
        int freeCells[CELLS];
        int count = 0;
        unsigned int mix = 0;
        for (int i = 0; i < CELLS; ++i)
        {
            if (board.isFree(i))
                freeCells[count++] = i;
            else
                mix = mix * 31u + static_cast<unsigned int>(i + 1);
        }
        if (count == 0)
            return -1;
        return freeCells[nextRandom(mix) % count];
    }
};

// Medium: win if possible, otherwise block, otherwise random.
class MediumStrategy : public RandomStrategy
{
private:
    // Returns a cell that completes a line for 'symbol', or -1.
    int findWinningCell(const Board& board, char symbol) const
    {
        for (int i = 0; i < CELLS; ++i)
        {
            Board copy = board;
            if (copy.place(i, symbol) && copy.hasWon(symbol))
                return i;
        }
        return -1;
    }

public:
    int chooseMove(const Board& board, char me) override
    {
        int cell = findWinningCell(board, me);
        if (cell == -1)
            cell = findWinningCell(board, otherSymbol(me));
        if (cell == -1)
            cell = RandomStrategy::chooseMove(board, me);
        return cell;
    }
};

// Hard: Minimax. Tries every possible game, so it never loses.
class MinimaxStrategy : public Strategy
{
private:
    // Score of the position from the point of view of 'me'.
    int minimax(const Board& board, char me, char turn, int depth) const
    {
        if (board.hasWon(me))
            return 10 - depth;                // prefer a fast win
        if (board.hasWon(otherSymbol(me)))
            return depth - 10;                // prefer a slow loss
        if (board.isFull())
            return 0;

        bool myTurn = (turn == me);
        int best = myTurn ? -100 : 100;
        for (int i = 0; i < CELLS; ++i)
        {
            Board next = board;
            if (!next.place(i, turn))
                continue;
            int score = minimax(next, me, otherSymbol(turn), depth + 1);
            if (myTurn ? score > best : score < best)
                best = score;
        }
        return best;
    }

public:
    int chooseMove(const Board& board, char me) override
    {
        int bestCell = -1;
        int bestScore = -100;
        for (int i = 0; i < CELLS; ++i)
        {
            Board next = board;
            if (!next.place(i, me))
                continue;
            int score = minimax(next, me, otherSymbol(me), 1);
            if (score > bestScore)
            {
                bestScore = score;
                bestCell = i;
            }
        }
        return bestCell;
    }
};

// -------------------------------------------------------------- Players
class Player
{
private:
    std::string mName;
    char mSymbol;

public:
    // Returns a cell index 0-8, or -1 to quit.
    virtual int chooseMove(const Board& board) = 0;
    virtual ~Player() = default;

    std::string getName() const { return mName; }
    char getSymbol() const { return mSymbol; }

protected:
    Player(const std::string& name, char symbol) : mName(name), mSymbol(symbol) {}
};

class HumanPlayer : public Player
{
public:
    HumanPlayer(const std::string& name, char symbol) : Player(name, symbol) {}

    int chooseMove(const Board& board) override
    {
        for (;;)
        {
            std::cout << "Choose a cell (1-9) or q to quit: ";
            char choice = readChoice();
            if (choice == 'q')
                return -1;
            int cell = choice - '1';
            if (board.isFree(cell))
                return cell;
            std::cout << "Invalid move, try again.\n";
        }
    }
};

class ComputerPlayer : public Player
{
private:
    Strategy* mStrategy;   // not owned: the strategy must outlive the player

public:
    ComputerPlayer(char symbol, Strategy* strategy)
        : Player("Computer", symbol), mStrategy(strategy) {}

    int chooseMove(const Board& board) override
    {
        int cell = mStrategy->chooseMove(board, getSymbol());
        std::cout << "Computer plays " << cell + 1 << '\n';
        return cell;
    }
};

// ----------------------------------------------------------------- Game
class Game
{
private:
    Board mBoard;
    Player* mPlayers[2];

public:
    Game(Player* first, Player* second) : mPlayers{first, second} {}

    // Plays one round. Both player types are used the same way.
    Result play()
    {
        mBoard.reset();
        for (int turn = 0; ; turn = 1 - turn)
        {
            Player* current = mPlayers[turn];
            std::cout << mBoard << current->getName() << "'s turn ("
                      << current->getSymbol() << ")\n";

            int cell = current->chooseMove(mBoard);
            if (cell == -1)
                return Result::Quit;
            mBoard.place(cell, current->getSymbol());

            if (mBoard.hasWon(current->getSymbol()))
            {
                std::cout << mBoard << current->getName() << " wins!\n";
                return (current->getSymbol() == 'X') ? Result::XWins : Result::OWins;
            }
            if (mBoard.isFull())
            {
                std::cout << mBoard << "Draw!\n";
                return Result::Draw;
            }
        }
    }
};
