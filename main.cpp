#include <iostream>
#include <vector>
#include <coroutine>
#include <random>
#include <chrono>
#include <thread>
#include <memory> 
#include <utility> 
#include <optional>

#ifdef _WIN32
#include <windows.h>
#endif

const int BOARD_SIZE = 4;
const char EMPTY = '.';
const std::vector<char> PLAYERS = { 'X', 'O', '#' };

template <typename T>
struct Generator {
    struct promise_type {
        T current_value;
        std::suspend_always yield_value(T value) {
            current_value = std::move(value);
            return {};
        }

        std::suspend_always initial_suspend() { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }
        void return_void() {}
        void unhandled_exception() { std::terminate(); }

        Generator get_return_object() {
            return Generator{ std::coroutine_handle<promise_type>::from_promise(*this) };
        }
    };

    std::coroutine_handle<promise_type> handle;
    Generator(std::coroutine_handle<promise_type> h) : handle(h) {}
    ~Generator() { if (handle) handle.destroy(); }

    Generator(const Generator&) = delete;
    Generator(Generator&& other) noexcept : handle(other.handle) {
        other.handle = nullptr;
    }

    bool next() {
        if (!handle.done()) {
            handle.resume();
        }
        return !handle.done();
    }

    const T& get() const {
        return handle.promise().current_value;
    }
};

using MoveCoordinates = std::pair<int, int>;

class Game {
public:
    std::vector<std::vector<char>> board;
private:
    int moves_count;
    int max_moves;

public:
    Game() : moves_count(0) {
        board.resize(BOARD_SIZE, std::vector<char>(BOARD_SIZE, EMPTY));
        max_moves = BOARD_SIZE * BOARD_SIZE;
    }

    void print_board() const {
        std::cout << "\n   ";
        for (int i = 0; i < BOARD_SIZE; ++i) std::cout << i << " ";
        std::cout << "\n";
        for (int i = 0; i < BOARD_SIZE; ++i) {
            std::cout << i << "  ";
            for (int j = 0; j < BOARD_SIZE; ++j) {
                std::cout << board[i][j] << " ";
            }
            std::cout << "\n";
        }
    }

    bool place_move(char symbol, int row, int col) {
        if (row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE && board[row][col] == EMPTY) {
            board[row][col] = symbol;
            moves_count++;
            std::cout << "Player [" << symbol << "] moved to (" << row << ", " << col << ")\n";
            return true;
        }
        return false;
    }

    bool check_win(char symbol) const {
        for (int i = 0; i < BOARD_SIZE; ++i) {
            bool row_win = true, col_win = true;
            for (int j = 0; j < BOARD_SIZE; ++j) {
                if (board[i][j] != symbol) row_win = false;
                if (board[j][i] != symbol) col_win = false;
            }
            if (row_win || col_win) return true;
        }

        bool d1_win = true, d2_win = true;
        for (int i = 0; i < BOARD_SIZE; ++i) {
            if (board[i][i] != symbol) d1_win = false;
            if (board[i][BOARD_SIZE - 1 - i] != symbol) d2_win = false;
        }

        return d1_win || d2_win;
    }

    bool is_full() const { return moves_count >= max_moves; }
};

Generator<MoveCoordinates> player_generator(char symbol, const Game& game_state) {
    std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());

    while (true) {
        std::vector<MoveCoordinates> empty_cells;
        for (int i = 0; i < BOARD_SIZE; ++i) {
            for (int j = 0; j < BOARD_SIZE; ++j) {
                if (game_state.board[i][j] == EMPTY) {
                    empty_cells.push_back({ i, j });
                }
            }
        }

        if (empty_cells.empty()) {
            co_return;
        }

        std::uniform_int_distribution<int> dist(0, empty_cells.size() - 1);
        MoveCoordinates move = empty_cells[dist(rng)];

        co_yield move;
    }
}

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    std::cout << " STARTING GAME\n";

    Game game;
    std::cout << "Board Size: " << BOARD_SIZE << "x" << BOARD_SIZE << "\n";
    game.print_board();

    std::cout << "Creating player generators\n";
    std::vector<Generator<MoveCoordinates>> players;
    players.push_back(player_generator(PLAYERS[0], game));
    players.push_back(player_generator(PLAYERS[1], game));
    players.push_back(player_generator(PLAYERS[2], game));

    bool game_over = false;
    int turn = 0;

    std::cout << "Starting turn cycle\n";

    while (!game_over) {
        int player_idx = turn % 3;
        char current_symbol = PLAYERS[player_idx];

        bool has_next_move = players[player_idx].next();

        if (!has_next_move) {
            if (game.is_full()) {
                std::cout << "\n DRAW \n";
                std::cout << "No empty cells remaining.\n";
            }
            else {
                std::cout << "\nWARNING: Player [" << current_symbol << "] finished unexpectedly.\n";
            }
            game_over = true;
            break;
        }

        MoveCoordinates move = players[player_idx].get();

        game.place_move(current_symbol, move.first, move.second);

        game.print_board();

        if (game.check_win(current_symbol)) {
            std::cout << "\n WINNER \n";
            std::cout << "Player [" << current_symbol << "] won the game!\n";
            game_over = true;
        }
        else if (game.is_full()) {
            std::cout << "\n DRAW \n";
            std::cout << "No empty cells remaining.\n";
            game_over = true;
        }

        turn++;
    }

    std::cout << "Game finished.\n";
    return 0;
}