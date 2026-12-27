#include <SDL3/SDL_init.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <cassert>
#include <print>
#include <random>
#include <vector>

enum class Cell {
    UNCOVERED = 0,
    SAFE_UNFLAGGED,
    MINE_UNFLAGGED,
    SAFE_FLAGGED,
    MINE_FLAGGED,
};

class Field {
    std::vector<Cell> m_cells{};
    std::vector<int> m_adjacent_counts{};
    size_t m_rows{};
    size_t m_cols{};

public:
    Cell& getCell(size_t row, size_t col)
    {
        assert(row < m_rows);
        assert(col < m_cols);
        assert(m_rows * m_cols == m_cells.size());
        return m_cells[row * m_cols + col];
    }

    Cell getCell(size_t row, size_t col) const
    {
        assert(row < m_rows);
        assert(col < m_cols);
        assert(m_rows * m_cols == m_cells.size());
        return m_cells[row * m_cols + col];
    }

    bool cellIsMine(int row, int col)
    {
        bool is_mine = false;
        if (row >= 0 && static_cast<size_t>(row) < m_rows && col >= 0 && static_cast<size_t>(col) < m_cols) {
            Cell cell = getCell(row, col);
            if (cell == Cell::MINE_FLAGGED || cell == Cell::MINE_UNFLAGGED) {
                is_mine = true;
            }
        }
        return is_mine;
    }

    // Returns the number of safe cells in the field
    size_t initialise(size_t rows, size_t cols, int num_mines, uint32_t seed)
    {
        if (rows * cols != m_cells.size()) {
            m_cells.resize(rows * cols);
        }
        m_rows = rows;
        m_cols = cols;

        std::mt19937 rng(seed);
        std::vector<size_t> all_indices(m_cells.size());
        size_t i = 0;
        for (auto& n : all_indices) {
            n = i;
            ++i;
        }
        std::vector<size_t> mine_indices{};
        mine_indices.reserve(num_mines);
        std::sample(all_indices.cbegin(), all_indices.cend(), std::back_inserter(mine_indices), num_mines,
                    rng);
        std::fill(m_cells.begin(), m_cells.end(), Cell::SAFE_UNFLAGGED);
        for (auto i : mine_indices) {
            m_cells[i] = Cell::MINE_UNFLAGGED;
        }

        const size_t safe_cells_count = m_cells.size() - num_mines;

        calculateAdjacentCounts();

        return safe_cells_count;
    }

    size_t getNumRows() const { return m_rows; }

    size_t getNumCols() const { return m_cols; }

    void calculateAdjacentCounts()
    {
        m_adjacent_counts.resize(m_cells.size());
        size_t i = 0;
        for (int row = 0; static_cast<size_t>(row) < m_rows; ++row) {
            for (int col = 0; static_cast<size_t>(col) < m_cols; ++col) {
                int n = 0;

                n += cellIsMine(row - 1, col - 1); // top left
                n += cellIsMine(row - 1, col);     // top middle
                n += cellIsMine(row - 1, col + 1); // top right
                n += cellIsMine(row, col + 1);     // middle right
                n += cellIsMine(row + 1, col + 1); // bottom right
                n += cellIsMine(row + 1, col);     // bottom middle
                n += cellIsMine(row + 1, col - 1); // bottom left
                n += cellIsMine(row, col - 1);     // middle left

                m_adjacent_counts[i] = n;

                ++i;
            }
        }
    }

    int getAdjacentCount(size_t row, size_t col) const { return m_adjacent_counts[row * m_cols + col]; }
};

enum class Difficulty {
    EASY,
    MEDIUM,
    HARD,
};

class Game {
    static constexpr uint32_t CELL_SIZE_PIXELS = 16;

    Field m_field{};
    size_t m_safe_cells_count{};
    size_t m_uncovered_cells_count{};
    bool m_first_click{};

public:
    void initialise(Difficulty difficulty, uint32_t seed)
    {
        size_t num_mines{};
        size_t rows{}, cols{};
        switch (difficulty) {
        case Difficulty::EASY:
            num_mines = 16;
            rows = 9;
            cols = 9;
            break;
        case Difficulty::MEDIUM:
            num_mines = 30;
            rows = 16;
            cols = 16;
            break;
        case Difficulty::HARD:
            num_mines = 100;
            rows = 24;
            cols = 24;
            break;
        }
        m_safe_cells_count = m_field.initialise(rows, cols, num_mines, seed);
        m_uncovered_cells_count = 0;
        m_first_click = true;
    }

    void render(SDL_Renderer* ren, float mouse_x, float mouse_y, bool mouse_down) const
    {
        SDL_FRect rect{};
        rect.w = CELL_SIZE_PIXELS;
        rect.h = CELL_SIZE_PIXELS;
        for (size_t row = 0; row < m_field.getNumRows(); ++row) {
            for (size_t col = 0; col < m_field.getNumCols(); ++col) {

                bool empty = false;
                SDL_Color colour{};
                switch (m_field.getCell(row, col)) {
                case Cell::UNCOVERED:
                    colour = {116, 195, 101, 255}; // grass
                    empty = true;
                    break;
                case Cell::SAFE_UNFLAGGED:
                case Cell::MINE_UNFLAGGED:
                    colour = {220, 220, 220, 255}; // covered
                    break;
                case Cell::SAFE_FLAGGED:
                case Cell::MINE_FLAGGED:
                    colour = {255, 52, 32, 255}; // flag
                    break;
                }
                if (mouse_x >= col * CELL_SIZE_PIXELS && mouse_x < (col + 1) * CELL_SIZE_PIXELS &&
                    mouse_y >= row * CELL_SIZE_PIXELS && mouse_y < (row + 1) * CELL_SIZE_PIXELS) {
                    // hovering
                    colour.r = static_cast<Uint8>(std::max(0, colour.r - 10));
                    colour.g = static_cast<Uint8>(std::max(0, colour.g - 10));
                    colour.b = static_cast<Uint8>(std::max(0, colour.b - 10));
                    if (mouse_down) {
                        colour.r = static_cast<Uint8>(std::max(0, colour.r - 10));
                        colour.g = static_cast<Uint8>(std::max(0, colour.g - 10));
                        colour.b = static_cast<Uint8>(std::max(0, colour.b - 10));
                    }
                }
                SDL_SetRenderDrawColor(ren, colour.r, colour.g, colour.b, colour.a);

                rect.x = col * CELL_SIZE_PIXELS;
                rect.y = row * CELL_SIZE_PIXELS;
                SDL_RenderFillRect(ren, &rect);

                if (empty) {
                    int adjacent_count = m_field.getAdjacentCount(row, col);
                    if (adjacent_count > 0) {
                        SDL_SetRenderDrawColor(ren, 255, 255, 255, colour.a);
                        SDL_RenderDebugTextFormat(ren, rect.x + 4, rect.y + 4, "%d", adjacent_count);
                    }
                }
                else {
                    SDL_SetRenderDrawColor(ren, 110, 110, 110, 255);
                    SDL_RenderRect(ren, &rect);
                }
            }
        }
    }

    auto getRequiredRenderSize() const
    {
        return std::make_pair(static_cast<uint32_t>(m_field.getNumRows() * CELL_SIZE_PIXELS),
                              static_cast<uint32_t>(m_field.getNumCols() * CELL_SIZE_PIXELS));
    }

    // returns (row, col)
    auto getCellIndicesFromCoords(float x, float y) const
    {
        const uint32_t row = y / CELL_SIZE_PIXELS;
        const uint32_t col = x / CELL_SIZE_PIXELS;
        return std::make_pair(row, col);
    }

    // returns true if a mine has been set off or the win condition has been met
    bool tryUncover(int row, int col, bool user_press)
    {
        bool first_click = m_first_click;
        m_first_click = false;
        if (row < 0 || static_cast<size_t>(row) >= m_field.getNumRows() || col < 0 ||
            static_cast<size_t>(col) >= m_field.getNumCols()) {
            return false;
        }
        auto& cell_ref = m_field.getCell(static_cast<size_t>(row), static_cast<size_t>(col));
        if (cell_ref == Cell::MINE_UNFLAGGED || cell_ref == Cell::MINE_FLAGGED) {
            if (first_click) {
                cell_ref = Cell::SAFE_UNFLAGGED;
                m_field.calculateAdjacentCounts();
                ++m_safe_cells_count;
            }
            else {
                return true;
            }
        }
        if (user_press && cell_ref == Cell::UNCOVERED) {
            // uncover all adjacent non-flagged cells if the number of adjacent flagged cells matches this
            // cell's adjacent count
            // if a non-flagged cell here contains a mine, the game ends
            int adjacent_mines_count =
                m_field.getAdjacentCount(static_cast<size_t>(row), static_cast<size_t>(col));

            std::println("Adjacent mines count: {}", adjacent_mines_count);

            const auto cell_is_flagged = [&](int row, int col) -> bool {
                if (row >= 0 && static_cast<size_t>(row) < m_field.getNumRows() && col >= 0 &&
                    static_cast<size_t>(col) < m_field.getNumCols()) {
                    const Cell cell = m_field.getCell(static_cast<size_t>(row), static_cast<size_t>(col));
                    if (cell == Cell::SAFE_FLAGGED || cell == Cell::MINE_FLAGGED) {
                        return true;
                    }
                    else {
                        return false;
                    }
                }
                else {
                    return false;
                }
            };

            const auto try_uncover_if_non_flagged = [&](int row, int col) -> bool {
                if (row >= 0 && static_cast<size_t>(row) < m_field.getNumRows() && col >= 0 &&
                    static_cast<size_t>(col) < m_field.getNumCols()) {
                    const Cell cell = m_field.getCell(static_cast<size_t>(row), static_cast<size_t>(col));
                    if (cell == Cell::SAFE_UNFLAGGED || cell == Cell::MINE_UNFLAGGED) {
                        return tryUncover(row, col, false);
                    }
                }
                return false;
            };

            int adjacent_flagged_count = 0;

            adjacent_flagged_count += cell_is_flagged(row - 1, col - 1); // top left
            adjacent_flagged_count += cell_is_flagged(row - 1, col);     // top middle
            adjacent_flagged_count += cell_is_flagged(row - 1, col + 1); // top right
            adjacent_flagged_count += cell_is_flagged(row, col + 1);     // middle right
            adjacent_flagged_count += cell_is_flagged(row + 1, col + 1); // bottom right
            adjacent_flagged_count += cell_is_flagged(row + 1, col);     // bottom middle
            adjacent_flagged_count += cell_is_flagged(row + 1, col - 1); // bottom left
            adjacent_flagged_count += cell_is_flagged(row, col - 1);     // middle left

            std::println("adjacent flagged count: {}", adjacent_flagged_count);

            if (adjacent_flagged_count == adjacent_mines_count) {
                // tryUncover() all the non-flagged adjacent cells
                bool hit_mine_or_won = false;
                hit_mine_or_won |= try_uncover_if_non_flagged(row - 1, col - 1); // top left
                hit_mine_or_won |= try_uncover_if_non_flagged(row - 1, col);     // top middle
                hit_mine_or_won |= try_uncover_if_non_flagged(row - 1, col + 1); // top right
                hit_mine_or_won |= try_uncover_if_non_flagged(row, col + 1);     // middle right
                hit_mine_or_won |= try_uncover_if_non_flagged(row + 1, col + 1); // bottom right
                hit_mine_or_won |= try_uncover_if_non_flagged(row + 1, col);     // bottom middle
                hit_mine_or_won |= try_uncover_if_non_flagged(row + 1, col - 1); // bottom left
                hit_mine_or_won |= try_uncover_if_non_flagged(row, col - 1);     // middle left
                if (hit_mine_or_won) {
                    return true;
                }
            }
        }
        if (cell_ref == Cell::SAFE_UNFLAGGED || cell_ref == Cell::SAFE_FLAGGED) {
            cell_ref = Cell::UNCOVERED;
            ++m_uncovered_cells_count;
            if (m_field.getAdjacentCount(row, col) == 0) {
                assert(tryUncover(row - 1, col - 1, false) == false); // top left
                assert(tryUncover(row - 1, col, false) == false);     // top middle
                assert(tryUncover(row - 1, col + 1, false) == false); // top right
                assert(tryUncover(row, col + 1, false) == false);     // middle right
                assert(tryUncover(row + 1, col + 1, false) == false); // bottom right
                assert(tryUncover(row + 1, col, false) == false);     // bottom middle
                assert(tryUncover(row + 1, col - 1, false) == false); // bottom left
                assert(tryUncover(row, col - 1, false) == false);     // middle left
            }
            assert(m_uncovered_cells_count <= m_safe_cells_count);
            if (m_uncovered_cells_count == m_safe_cells_count) {
                return true;
            }
        }
        return false;
    }

    bool gameIsWon() const { return m_uncovered_cells_count == m_safe_cells_count; }

    void toggleFlag(int row, int col)
    {
        Cell& cell = m_field.getCell(row, col);
        switch (cell) {
        case Cell::SAFE_UNFLAGGED:
            cell = Cell::SAFE_FLAGGED;
            break;
        case Cell::MINE_UNFLAGGED:
            cell = Cell::MINE_FLAGGED;
            break;
        case Cell::SAFE_FLAGGED:
            cell = Cell::SAFE_UNFLAGGED;
            break;
        case Cell::MINE_FLAGGED:
            cell = Cell::MINE_UNFLAGGED;
            break;
        default:
            break;
        }
    }
};

int main(int argc, char** argv)
{

    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        std::println(stderr, "SDL_InitSubSystem() error: {}", SDL_GetError());
        return EXIT_FAILURE;
    }

    uint32_t window_width = 640;
    uint32_t window_height = 640;

    SDL_WindowFlags window_flags{};
    window_flags |= SDL_WINDOW_HIDDEN; // window is shown later
    window_flags |= SDL_WINDOW_RESIZABLE;
    SDL_Window* win{};
    SDL_Renderer* ren{};
    if (!SDL_CreateWindowAndRenderer("Minesweeper!", window_width, window_height, window_flags, &win, &ren)) {
        std::println(stderr, "SDL_CreateWindowAndRenderer() error: {}", SDL_GetError());
        return EXIT_FAILURE;
    }

    SDL_SetRenderVSync(ren, true);

    SDL_Texture* render_target = nullptr;

    const auto cleanup = [&]() {
        if (render_target) {
            SDL_DestroyTexture(render_target);
        }
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        SDL_Quit();
    };

    const SDL_PixelFormat window_pixel_format = SDL_GetWindowPixelFormat(win);
    if (window_pixel_format == SDL_PIXELFORMAT_UNKNOWN) {
        std::println(stderr, "SDL_GetWindowPixelFormat() error: {}", SDL_GetError());
        cleanup();
        return EXIT_FAILURE;
    }

    // game variables:
    bool running = true;
    float window_mouse_x{}, window_mouse_y{};
    bool left_mouse_down = false;
    bool right_mouse_down = false;
    Game game{};
    constexpr uint32_t INITIAL_GAME_SEED = 124;
    uint32_t game_seed = INITIAL_GAME_SEED;
    Difficulty game_difficulty = Difficulty::EASY;

    game.initialise(game_difficulty, game_seed);

    if (!SDL_ShowWindow(win)) {
        std::println(stderr, "SDL_ShowWindow() error: {}", SDL_GetError());
        cleanup();
        return EXIT_FAILURE;
    }

    while (running) {
        bool left_mouse_pressed = false;
        bool right_mouse_pressed = false;

        SDL_Event ev{};
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
            case SDL_EVENT_QUIT:
                running = false;
            case SDL_EVENT_KEY_DOWN:
                switch (ev.key.scancode) {
                case SDL_SCANCODE_ESCAPE:
                    running = false;
                    break;
                case SDL_SCANCODE_1:
                    game_seed = INITIAL_GAME_SEED;
                    game.initialise(Difficulty::EASY, game_seed);
                    break;
                case SDL_SCANCODE_2:
                    game_seed = INITIAL_GAME_SEED;
                    game.initialise(Difficulty::MEDIUM, game_seed);
                    break;
                case SDL_SCANCODE_3:
                    game_seed = INITIAL_GAME_SEED;
                    game.initialise(Difficulty::HARD, game_seed);
                    break;
                default:
                    break;
                }
                break;
            case SDL_EVENT_MOUSE_MOTION:
                window_mouse_x = ev.motion.x;
                window_mouse_y = ev.motion.y;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                switch (ev.button.button) {
                case SDL_BUTTON_LEFT:
                    left_mouse_down = true;
                    break;
                case SDL_BUTTON_RIGHT:
                    right_mouse_down = true;
                    break;
                }
                break;
            case SDL_EVENT_MOUSE_BUTTON_UP:
                switch (ev.button.button) {
                case SDL_BUTTON_LEFT:
                    left_mouse_pressed = left_mouse_down && !left_mouse_pressed;
                    left_mouse_down = false;
                    break;
                case SDL_BUTTON_RIGHT:
                    right_mouse_pressed = right_mouse_down && !right_mouse_pressed;
                    right_mouse_down = false;
                    break;
                }
                break;
            }
        }

        // logic

        float current_width{}, current_height{};
        if (render_target) {
            SDL_GetTextureSize(render_target, &current_width, &current_height);
        }
        const auto [game_width, game_height] = game.getRequiredRenderSize();
        if (!render_target || //
            static_cast<uint32_t>(current_width) != game_width ||
            static_cast<uint32_t>(current_height) != game_height) {
            if (render_target) {
                SDL_DestroyTexture(render_target);
            }
            render_target = SDL_CreateTexture(ren, window_pixel_format, SDL_TEXTUREACCESS_TARGET,
                                              static_cast<int>(game_width), static_cast<int>(game_height));
            if (!render_target) {
                std::println(stderr, "SDL_CreateTexture() error: {}", SDL_GetError());
                cleanup();
                return EXIT_FAILURE;
            }
            SDL_SetTextureScaleMode(render_target, SDL_SCALEMODE_NEAREST);
            SDL_SetTextureBlendMode(render_target, SDL_BLENDMODE_NONE);
        }

        // convert mouse coordinates to render coordinates to game coordinates
        float game_mouse_x{}, game_mouse_y{};
        {
            float render_mouse_x{}, render_mouse_y{};
            if (!SDL_RenderCoordinatesFromWindow(ren, window_mouse_x, window_mouse_y, &render_mouse_x,
                                                 &render_mouse_y)) {
                std::println(stderr, "SDL_RenderCoordinatesFromWindow() error: {}", SDL_GetError());
                cleanup();
                return EXIT_FAILURE;
            }
            int render_width{}, render_height{};
            if (!SDL_GetRenderOutputSize(ren, &render_width, &render_height)) {
                std::println(stderr, "SDL_GetRenderOutputSize() error: {}", SDL_GetError());
                cleanup();
                return EXIT_FAILURE;
            }
            const float x_lerp = render_mouse_x / render_width;
            const float y_lerp = render_mouse_y / render_height;
            game_mouse_x = game_width * x_lerp;
            game_mouse_y = game_height * y_lerp;
        }

        const auto [hovered_row, hovered_col] = game.getCellIndicesFromCoords(game_mouse_x, game_mouse_y);
        if (right_mouse_pressed) {
            game.toggleFlag(hovered_row, hovered_col);
            std::println("row: {}, col: {}", hovered_row, hovered_col);
        }
        else if (left_mouse_pressed) {
            if (game.tryUncover(hovered_row, hovered_col, true)) {
                if (game.gameIsWon()) {
                    ++game_seed;
                    game.initialise(game_difficulty, game_seed);
                    std::println("You won!");
                }
                else {
                    // hit a mine
                    std::println("GAME OVER :(");
                    running = false;
                }
            }
        }

        // render

        if (!SDL_SetRenderTarget(ren, render_target)) {
            std::println(stderr, "SDL_SetRenderTarget() error: {}", SDL_GetError());
            cleanup();
            return EXIT_FAILURE;
        }
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);

        game.render(ren, game_mouse_x, game_mouse_y, left_mouse_down);

        if (!SDL_SetRenderTarget(ren, nullptr)) {
            std::println(stderr, "SDL_SetRenderTarget() error: {}", SDL_GetError());
            cleanup();
            return EXIT_FAILURE;
        }
        SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
        SDL_RenderClear(ren);
        SDL_RenderTexture(ren, render_target, nullptr, nullptr);

        SDL_RenderPresent(ren);
    }

    cleanup();
    return 0;
}
