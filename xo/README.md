# Name of the team is : ( simple coder )


# Tic-Tac-Toe (X-O) - OOP Course Project 3

Written in C++17, with a Windows GUI and a console version.

## Build and run

GUI (Windows):

    clang++ -std=c++17 gui.cpp -o xo_gui.exe -mwindows -static -lgdiplus -lgdi32
    .\xo_gui.exe

Console:

    clang++ -std=c++17 -Wall -Wextra main.cpp -o xo.exe
    .\xo.exe

Tests:

    clang++ -std=c++17 -O2 tests.cpp -o tests.exe
    .\tests.exe

Keep all the source files in the same folder. `game.h` holds the game logic, `match.h` the GUI turn
management, `gui.cpp` the window (Win32 API), and `main.cpp` the console version.

## Features

- Player vs Player and Player vs Computer
- Difficulty: Easy (random), Medium (wins or blocks), Hard (Minimax)
- Choose X or O and who moves first (changing a setting resets the score)
- Invalid input is rejected; q quits
- Score across rounds, new round, reset score

## Class diagram

See `uml.png` (source: `uml.mmd`).

## OOP concepts

- **Encapsulation:** `Board` cells are private and change only through `place` and `reset`.
- **Inheritance:** `HumanPlayer` and `ComputerPlayer` extend `Player`; three strategies extend `Strategy`.
- **Polymorphism:** `Game` calls `chooseMove` through `Player*` without knowing the real type.
- **Abstraction:** `ComputerPlayer` only knows the `Strategy` interface. `Player` and `Strategy`
  are abstract (pure virtual `chooseMove`), so they cannot be created directly.

## Minimax

Minimax tries every possible continuation of the game and assumes both sides play their best.

1. If the computer has won, the score is `10 - depth`.
2. If the opponent has won, the score is `depth - 10`.
3. A full board with no winner scores `0`.
4. Otherwise, on the computer's turn take the highest score of all moves; on the opponent's turn
   take the lowest.

Subtracting the depth makes the computer prefer a quick win and a late loss. Each move is tried on
a copy of the board, so the real board is never changed. The computer picks the move with the best
score.

## Test cases

| Case | Expected |
|---|---|
| Each of the 8 winning lines, for X and for O | Win detected for the right symbol only |
| Full board with no line | Draw |
| Unfinished board | No winner, not full |
| Occupied cell, index outside the board, wrong symbol | Move rejected |
| `get(9)` | Throws `std::out_of_range` |
| `reset` | Board is empty |
| GUI turns: no click, occupied cell, move after the round ends | Ignored |
| Easy | Picks a free cell |
| Medium | Wins first, otherwise blocks |
| Hard, against every possible opponent move, starting or second | Never loses |

## Limitation

Easy mode uses a small pseudo-random generator, so the same sequence of moves in a new run of the
program gets the same replies.
