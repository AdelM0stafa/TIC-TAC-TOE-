#include "game.h"

struct Score
{
    int one = 0;
    int two = 0;
    int draws = 0;
};

// Repeats the question until the answer is one of 'valid' (or q).
char ask(const std::string& question, const std::string& valid)
{
    for (;;)
    {
        std::cout << question;
        char choice = readChoice();
        if (choice == 'q')
            return choice;
        for (char option : valid)
            if (choice == option)
                return choice;
        std::cout << "Invalid choice, try again.\n";
    }
}

// Plays rounds until the user goes back to the menu (true) or quits (false).
bool playRounds(Player* one, Player* two, bool oneStarts)
{
    Score score;
    Game game(oneStarts ? one : two, oneStarts ? two : one);

    for (;;)
    {
        Result result = game.play();
        if (result == Result::Quit)
            return false;

        if (result == Result::Draw)
            ++score.draws;
        else if ((result == Result::XWins) == (one->getSymbol() == 'X'))
            ++score.one;
        else
            ++score.two;

        char next = '2';
        while (next == '2')
        {
            std::cout << "\nScore - " << one->getName() << ": " << score.one
                      << "  " << two->getName() << ": " << score.two
                      << "  Draws: " << score.draws << '\n';
            next = ask("1) New round  2) Reset score  3) Main menu  q) Quit: ", "123");
            if (next == '2')
                score = Score{};
        }
        if (next == '3')
            return true;
        if (next == 'q')
            return false;
    }
}

int main()
{
    // One object of each difficulty, alive for the whole program.
    RandomStrategy easy;
    MediumStrategy medium;
    MinimaxStrategy hard;

    std::cout << "=== Tic-Tac-Toe ===\n";
    bool running = true;
    while (running)
    {
        char mode = ask("\n1) Player vs Player  2) Player vs Computer  q) Quit: ", "12");
        if (mode == 'q')
            break;

        Strategy* strategy = &easy;
        if (mode == '2')
        {
            char level = ask("Difficulty: 1) Easy  2) Medium  3) Hard: ", "123");
            if (level == 'q')
                break;
            if (level == '2')
                strategy = &medium;
            else if (level == '3')
                strategy = &hard;
        }

        char pick = ask("Player 1, choose your symbol (x/o): ", "xXoO");
        if (pick == 'q')
            break;
        char symbol = (pick == 'x' || pick == 'X') ? 'X' : 'O';

        char first = ask("Who moves first? 1) Player 1  2) Opponent: ", "12");
        if (first == 'q')
            break;

        HumanPlayer one("Player 1", symbol);
        HumanPlayer human("Player 2", otherSymbol(symbol));
        ComputerPlayer computer(otherSymbol(symbol), strategy);

        Player* two = &human;
        if (mode == '2')
            two = &computer;

        running = playRounds(&one, two, first == '1');
    }
    std::cout << "Goodbye!\n";
    return 0;
}
