[README (1).md](https://github.com/user-attachments/files/36203885/README.1.md)
# ♟️ Advanced C++ Chess Game

A standalone desktop chess application built entirely in **C++17**,
featuring a custom chess engine, a graphical user interface powered by
**Raylib**, and an AI opponent.

This README covers the project's features, engine and UI design,
dependencies, Windows setup, build instructions, gameplay, source-code
organization, and troubleshooting.

## Table of Contents

1.  [Project Overview & Features](#1-project-overview--features)
2.  [How the Chess Engine Works](#2-how-the-chess-engine-works)
3.  [How the UI Works](#3-how-the-ui-works)
4.  [Dependencies & Environment
    Setup](#4-dependencies--environment-setup)
5.  [Folder Structure & Naming
    Conventions](#5-folder-structure--naming-conventions)
6.  [Build from the Command Line](#6-build-from-the-command-line)
7.  [Build & Run with VS Code](#7-build--run-with-vs-code)
8.  [How to Play](#8-how-to-play)
9.  [Code Architecture](#9-code-architecture)
10. [Troubleshooting & FAQ](#10-troubleshooting--faq)

------------------------------------------------------------------------

## 1. Project Overview & Features

The project is written entirely from scratch in **C++17**. It does not
rely on external chess engines or pre-made board logic.

### Key Features

-   **Game modes:** Player vs Player (local hotseat) and Player vs
    Computer.
-   **AI difficulty:** Four levels --- Easy, Medium, Hard, and Expert.
-   **Complete chess rules:** Castling, en passant, pawn promotion,
    checkmate, stalemate, the 50-move rule, and insufficient-material
    draws.
-   **Advanced UI:** Smooth piece animations, legal-move highlighting,
    check highlighting, live move history in SAN notation, and player
    clocks.
-   **Modern appearance:** The board and pieces are drawn dynamically
    using geometric primitives; no external image assets are required.

## 2. How the Chess Engine Works

The engine is the brain of the game and is designed for speed and
efficiency.

### 0x88 Board Representation

The board is stored in a one-dimensional array of 128 elements. This
representation makes it possible to detect whether a square is off the
board with a simple bitwise operation:

``` cpp
if (square & 0x88)
```

This avoids repeated, more expensive boundary checks.

### Move Generation

The engine first generates **pseudo-legal moves**. These follow each
piece's movement rules but may leave the moving side's king in check.
Each candidate move is then simulated and checked to ensure that it is
fully legal.

### Alpha-Beta Pruning

The AI uses alpha-beta search to avoid exploring branches of the move
tree that cannot improve the current result. This reduces the search
space and allows the engine to search deeper.

### Iterative Deepening

The engine searches progressively deeper: one ply, then two, then three,
and so on, until the time limit is reached. This approach helps ensure
that a usable move is available even if the search must stop.

### Transposition Table and Zobrist Hashing

Each board position is assigned a 64-bit Zobrist hash. When the engine
encounters a position it has already evaluated, it can reuse the stored
result instead of calculating it again.

### Position Evaluation

The evaluation function considers material values and piece-square
tables (PSTs). For example, a pawn is valued at 100 and a queen at 900.
Piece-square tables encourage useful positioning, such as placing
knights near the center and keeping the king safe during the middlegame.

### Tapered Evaluation

The engine distinguishes between the middlegame and endgame. The king is
encouraged to remain safer during the middlegame, while in the endgame
it is encouraged to move toward the center and support its pawns.

## 3. How the UI Works

The graphical interface is powered by **Raylib** and runs at
approximately 60 frames per second.

### Piece Rendering

Pieces are not loaded from image files. They are drawn using Raylib
geometric primitives such as `DrawCircleV`, `DrawTriangle`, and
`DrawRectangleLinesEx`. This keeps the executable small and allows the
pieces to scale with the board.

### Animation

When a move is made, the piece's starting and ending coordinates are
recorded. A smoothstep easing function interpolates its position over
approximately 0.16 seconds, creating a sliding animation.

### Input Handling

Mouse coordinates are converted into 0x88 board squares. When a piece is
selected, the engine generates its legal moves. The UI displays dots on
empty destination squares and rings around enemy pieces that can be
captured.

## 4. Dependencies & Environment Setup

To build this project on Windows, you need a C++ compiler and the Raylib
library.

> **Important:** Use the MinGW build of Raylib together with the
> `w64devkit` GCC compiler. Microsoft Visual Studio (MSVC) `.lib` files
> are not compatible with this GCC setup.

### 4.1 Compiler: w64devkit

-   **What it is:** A portable GCC-based C++ compiler for Windows.
-   **Download:** Get the `.7z` archive from the [w64devkit GitHub
    repository](https://github.com/skeeto/w64devkit).
-   **Extract to:** `C:\w64devkit`
-   **Required compiler path:** `C:\w64devkit\bin\g++.exe`
-   **Debugger path:** `C:\w64devkit\bin\gdb.exe`

### 4.2 Graphics Library: Raylib 6.2

-   **What it is:** A library used for graphics, rendering, and game
    development.
-   **Download:** Visit the [Raylib releases
    page](https://github.com/raysan5/raylib/releases).
-   **Required package:** `raylib-6.2_win64_mingw-w64.zip`
-   **Do not use:** The MSVC package.
-   **Extract to:** `C:\raylib`
-   **Expected library directory:**
    `C:\raylib\raylib-6.2_win64_mingw-w64\`

### 4.3 Editor: Visual Studio Code

1.  Install [Visual Studio Code](https://code.visualstudio.com/).
2.  Open the Extensions view.
3.  Install Microsoft's **C/C++** extension.

## 5. Folder Structure & Naming Conventions

The following directory layout is expected by the build configuration.
Keep the folder names and paths consistent, or update the configuration
files to match your own installation.

``` text
C:\
├── w64devkit\
│   └── bin\
│       ├── g++.exe
│       └── gdb.exe
│
├── raylib\
│   └── raylib-6.2_win64_mingw-w64\
│       ├── include\
│       │   └── raylib.h
│       └── lib\
│           └── libraylib.a
│
└── Users\
    └── hp\
        └── Documents\
            └── chessgame\
                ├── chess.cpp
                ├── README.md
                └── .vscode\
                    ├── tasks.json
                    ├── c_cpp_properties.json
                    └── launch.json
```

The example project location used in the commands below is:

``` text
C:\Users\hp\Documents\chessgame
```

If your project is stored elsewhere, change the working directory and VS
Code settings accordingly.

## 6. Build from the Command Line

You can compile the game manually using Windows PowerShell.

### Step 1: Open the project directory

``` powershell
cd C:\Users\hp\Documents\chessgame
```

### Step 2: Compile the source file

``` powershell
C:\w64devkit\bin\g++.exe chess.cpp -o chess.exe -I C:\raylib\raylib-6.2_win64_mingw-w64\include -L C:\raylib\raylib-6.2_win64_mingw-w64\lib -lraylib -lopengl32 -lgdi32 -lwinmm -lstdc++ -static -O2
```

### Compiler flags explained

  -----------------------------------------------------------------------
  Flag                                Purpose
  ----------------------------------- -----------------------------------
  `chess.cpp`                         C++ source file to compile.

  `-o chess.exe`                      Names the output executable.

  `-I ...\include`                    Tells the compiler where to find
                                      `raylib.h`.

  `-L ...\lib`                        Tells the linker where to find the
                                      Raylib library.

  `-lraylib`                          Links the Raylib library.

  `-lopengl32 -lgdi32 -lwinmm`        Links Windows libraries required
                                      for graphics, rendering, and
                                      timing.

  `-lstdc++`                          Links the standard C++ library,
                                      used by features such as
                                      `std::thread`.

  `-static`                           Requests static linking of the
                                      required runtime libraries.

  `-O2`                               Enables optimization to improve
                                      performance, which is important for
                                      AI search.
  -----------------------------------------------------------------------

### Step 3: Run the game

``` powershell
.\chess.exe
```

## 7. Build & Run with VS Code

Create a `.vscode` folder in the project directory and add the following
three configuration files. These settings enable **Ctrl+Shift+B** to
build the game and **F5** to launch it with the debugger.

### 7.1 `tasks.json` --- Build Task

This file tells VS Code how to compile the project. The
`"isDefault": true` setting marks this as the default build task.

``` json
{
    "version": "2.0.0",
    "tasks": [
        {
            "label": "build chess",
            "type": "shell",
            "command": "C:/w64devkit/bin/g++.exe",
            "args": [
                "${workspaceFolder}/chess.cpp",
                "-o",
                "${workspaceFolder}/chess.exe",
                "-I", "C:/raylib/raylib-6.2_win64_mingw-w64/include",
                "-L", "C:/raylib/raylib-6.2_win64_mingw-w64/lib",
                "-lraylib",
                "-lopengl32",
                "-lgdi32",
                "-lwinmm",
                "-lstdc++",
                "-static",
                "-O2"
            ],
            "group": {
                "kind": "build",
                "isDefault": true
            },
            "problemMatcher": ["$gcc"]
        }
    ]
}
```

### 7.2 `c_cpp_properties.json` --- IntelliSense Configuration

This file configures the compiler and include paths used by VS Code's
C/C++ IntelliSense.

``` json
{
    "version": 4,
    "configurations": [
        {
            "name": "Win64",
            "includePath": [
                "${workspaceFolder}/**",
                "C:/raylib/raylib-6.2_win64_mingw-w64/include"
            ],
            "defines": [],
            "compilerPath": "C:/w64devkit/bin/g++.exe",
            "cStandard": "c17",
            "cppStandard": "c++17",
            "intelliSenseMode": "windows-gcc-x64"
        }
    ]
}
```

### 7.3 `launch.json` --- Debugger Configuration

This file configures GDB to launch the compiled game. The
`preLaunchTask` setting builds the project before starting the debugger.

``` json
{
    "version": "0.2.0",
    "configurations": [
        {
            "name": "Run Chess",
            "type": "cppdbg",
            "request": "launch",
            "program": "${workspaceFolder}/chess.exe",
            "cwd": "${workspaceFolder}",
            "stopAtEntry": false,
            "externalConsole": true,
            "MIMode": "gdb",
            "miDebuggerPath": "C:/w64devkit/bin/gdb.exe",
            "preLaunchTask": "build chess"
        }
    ]
}
```

### Run from VS Code

1.  Open the `chessgame` folder in VS Code.
2.  Press **Ctrl+Shift+B** to build the project.
3.  Press **F5** to build and launch it with the debugger.

## 8. How to Play

### Launch the Game

-   Double-click `chess.exe`, or
-   Press **F5** in VS Code.

### Main Menu

1.  Choose **Player vs Player** or **Player vs Computer**.
2.  In Player vs Computer mode, select a difficulty level from Easy to
    Expert.
3.  Choose whether to play as White or Black.
4.  Click **START GAME**.

### Making Moves

1.  Click one of your pieces.
2.  Legal destination squares are displayed:
    -   Small dark dots indicate empty squares.
    -   Rings indicate enemy pieces that can be captured.
3.  Click a highlighted destination to make the move.

### Pawn Promotion

When a pawn reaches the opposite end of the board, a promotion popup
appears. Select **Queen**, **Rook**, **Bishop**, or **Knight**.

### Side Panel Controls

  Control      Action
  ------------ --------------------------------------------------
  **Undo**     Takes back your last move and the AI's response.
  **Flip**     Rotates the board by 180 degrees.
  **Resign**   Ends the current game.
  **New**      Returns to the main menu.

## 9. Code Architecture

The entire game is implemented in a single source file: `chess.cpp`. The
file is organized into the following logical sections.

### Raylib Macro Handling

Raylib defines a color macro named `WHITE`, while the chess engine also
uses `WHITE` as a player or side identifier. The relevant Raylib color
macros are undefined immediately after including `raylib.h` to prevent
naming conflicts.

### Engine Types & Zobrist Hashing

Defines the `ChessColor` enum, piece values, piece-square tables, and
Zobrist hashing tables used by the transposition table.

### `Board` Structure

Contains the core chess-position logic, including:

-   The 0x88 board array: `int b[128]`.
-   FEN loading through `setFen`.
-   Attack detection through `isAttacked`.
-   Pseudo-legal move generation through `genPseudo`.
-   Move execution and reversal through make/unmake logic.

### `evaluate(Board& b)`

Evaluates a position using material values, piece-square tables, pawn
structure, and bishop-pair bonuses.

### `Search` Structure

Contains the AI search implementation, including:

-   `quiesce()` for quiescence search.
-   `negamax()` for position search, including null-move pruning and
    late-move reductions (LMR).
-   `findBestMove()` to manage iterative deepening and threading.

### UI & Raylib

Contains UI constants such as colors and dimensions, drawing functions
for chess pieces (`drawPawn`, `drawKnight`, and others), and the
`UIGame` structure that manages the main loop, rendering, and mouse
input.

## 10. Troubleshooting & FAQ

### The compiler cannot find `raylib.h`

-   Confirm that Raylib was extracted to `C:\raylib`.

-   Check that this file exists:

    ``` text
    C:\raylib\raylib-6.2_win64_mingw-w64\include\raylib.h
    ```

-   Verify that the `-I` include path in the build command matches your
    installation.

### The linker cannot find Raylib

-   Confirm that `libraylib.a` exists in the Raylib `lib` directory.
-   Verify that the `-L` path points to that directory.
-   Make sure you downloaded the MinGW package rather than the MSVC
    package.

### VS Code shows unresolved include warnings

Check that `c_cpp_properties.json` uses the correct compiler path and
Raylib include directory. These warnings can be caused by an
IntelliSense configuration that does not match the actual build
environment.

### The build task cannot find the compiler

Confirm that `g++.exe` is located at:

``` text
C:\w64devkit\bin\g++.exe
```

If you installed w64devkit elsewhere, update the compiler path in both
`tasks.json` and `c_cpp_properties.json`.

### My project is not in the example folder

The README uses `C:\Users\hp\Documents\chessgame` as an example project
location. You can use a different location, but open the correct project
folder in VS Code and keep the compiler and Raylib paths consistent with
your setup.
