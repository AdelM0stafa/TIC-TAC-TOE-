// Turn management for the GUI, independent of any window code.
#pragma once
#include "game.h"

enum class State { Playing, XWins, OWins, Draw };

// A human whose move comes from a mouse click.
class ClickPlayer : public Player
{
private:
    int mClicked = -1;

public:
    ClickPlayer(const std::string& name, char symbol) : Player(name, symbol) {}

    void click(int cell) { mClicked = cell; }

    // Returns the clicked cell (only once), or -1 if nothing was clicked.
    int chooseMove(const Board& board) override
    {
        int cell = mClicked;
        mClicked = -1;
        return board.isFree(cell) ? cell : -1;
    }
};

// One round, played one move at a time.
class Match
{
private:
    Board mBoard;
    Player* mPlayers[2] = {nullptr, nullptr};
    int mTurn = 0;
    State mState = State::Playing;

public:
    void start(Player* first, Player* second)
    {
        mBoard.reset();
        mPlayers[0] = first;
        mPlayers[1] = second;
        mTurn = 0;
        mState = State::Playing;
    }

    const Board& board() const { return mBoard; }
    State state() const { return mState; }
    Player* current() const { return mPlayers[mTurn]; }

    // Asks the current player for a move. Returns false if no move was made.
    bool step()
    {
        if (mState != State::Playing)
            return false;

        Player* player = current();
        if (!mBoard.place(player->chooseMove(mBoard), player->getSymbol()))
            return false;

        if (mBoard.hasWon(player->getSymbol()))
            mState = (player->getSymbol() == 'X') ? State::XWins : State::OWins;
        else if (mBoard.isFull())
            mState = State::Draw;
        else
            mTurn = 1 - mTurn;
        return true;
    }
};
