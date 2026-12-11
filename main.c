#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(path) _mkdir(path)
#else
#define MKDIR(path) mkdir(path, 0755)
#endif

#define WINDOW_WIDTH 600
#define WINDOW_HEIGHT 400

#define SNAKE_SIZE 40
#define FRUIT_SIZE SNAKE_SIZE
#define MAX_SNAKE_LENGTH (WINDOW_HEIGHT / SNAKE_SIZE) * (WINDOW_WIDTH / SNAKE_SIZE)

#define MAX_INPUT_BUFFER_SIZE 4

#define MOVEMENT_DISTANCE 40
#define TIME_DELAY 120

#define bool _Bool
#define true 1
#define false 0

// Folder tempat menyimpan texture-texture yang jarang berubah, supaya tidak perlu
// digambar ulang dari nol setiap kali game dijalankan.
#define ASSET_DIR "aset"

#define BG_TEXTURE_PATH     ASSET_DIR "/bg.bmp"
#define FRUIT_TEXTURE_PATH  ASSET_DIR "/fruit.bmp"
#define HEAD_TEXTURE_PATH   ASSET_DIR "/head.bmp"
#define TONGUE_TEXTURE_PATH ASSET_DIR "/tongue.bmp"
#define BODY_TEXTURE_PATH   ASSET_DIR "/body.bmp"
#define MENU_TEXTURE_PATH   ASSET_DIR "/menu.bmp"
#define PAUSE_TEXTURE_PATH  ASSET_DIR "/pause.bmp"

typedef Uint32 u32;
typedef Uint8 u8;
typedef int32_t i32;

typedef enum : u8
{
    NONE = 0,
    UP,
    DOWN,
    LEFT,
    RIGHT
} Movement;

typedef struct Snake
{
    struct Snake *next;
    i32 x, y;
    union
    {
        i32 w, h;
    };
    Movement m;
} Snake;

typedef struct

{
    i32 x, y;
    union
    {
        i32 w, h;
    };
} Fruit;

typedef enum
{
    GAME_MENU = 0,
    GAME_RUNNING,
    GAME_PAUSED,
    GAME_QUIT,
    GAME_OVER,
    GAME_WIN
} GameState;

// Struct untuk menyimpan lokasi tombol (dipakai untuk deteksi klik/hover)
typedef struct
{
    SDL_Rect rect;
} Button;

typedef struct
{
    SDL_Texture *bg_texture;     // 8
    SDL_Texture *fruit_texture;  // 8
    SDL_Texture *head_texture;   // 8
    SDL_Texture *tongue_texture; // 8
    SDL_Texture *body_texture;   // 8
    SDL_Texture *menu_texture;   // 8 
    SDL_Texture *retry_texture;  // 8
    SDL_Texture *pause_texture;  // 8
    SDL_Texture *win_texture;    // 8
} GameTexture;

typedef struct
{
    GameTexture game_texture;    // 40
    Snake snake;                 // 24
    Fruit fruit;                 // 12
    TTF_Font *font;              // 8
    GameState game_state;        // 4
    u32 score;                   // 4
    u32 snake_len;               // 4
} GameData;

typedef struct
{
    i32 x, y;
} Snake_Pos;

typedef struct
{
    Movement m[MAX_INPUT_BUFFER_SIZE];
    u8 front;
    u8 rear;
} Queue;

bool is_queue_empty(Queue *q)
{
    return q->front == q->rear;
}

void push_movement(Queue *q, Movement m)
{
    if ((q->rear + 1) % MAX_INPUT_BUFFER_SIZE == q->front)
    {
        return;
    }

    q->m[q->rear] = m;
    q->rear = (q->rear + 1) % MAX_INPUT_BUFFER_SIZE;
}

Movement pop_movement(Queue *q)
{
    if (is_queue_empty(q))
    {
        return NONE;
    }
    Movement m = q->m[q->front];
    q->front = (q->front + 1) % MAX_INPUT_BUFFER_SIZE;
    return m;
}

GameData game;
Queue input_buffer;
Snake_Pos position[MAX_SNAKE_LENGTH] = {[0 ... MAX_SNAKE_LENGTH - 1] = {0, 0}};

// Tombol-tombol menu, retry, pause, dan win (posisi dihitung menyesuaikan ukuran window)
Button btn_play;
Button btn_menu_quit;
Button btn_retry;
Button btn_back_to_menu;
Button btn_retry_quit;
Button btn_resume;
Button btn_pause_quit;
Button btn_win_back_to_menu;
Button btn_win_retry;
Button btn_win_quit;

void process_event(SDL_Window *window, GameData *game);
void process_collision(GameData *game);
void process_render(SDL_Renderer *renderer, GameData *game);
void process_movement(Snake *snake);

void update_snake_pos(GameData *game);

bool initialize_textures(SDL_Renderer *renderer, GameData *game);
void initialize();

// Menentukan posisi tombol menu & pause (rect btn_play, btn_menu_quit, dst).
// Dipisah dari penggambaran texture supaya posisi tombol tidak bergantung pada
// apakah texture-nya digambar ulang atau di-load dari file cache.
void layout_menu_buttons(void);
void layout_pause_buttons(void);

void spawn_fruit(GameData *game);
void make_body2(Snake *head, const i32 x, const i32 y, u32 movement);
Snake *make_body1(const i32 x, const i32 y, u32 movement);

void free_memory();

// Fungsi bantu untuk menggambar rectangle dengan rounded corner (dipakai untuk tombol)
void draw_rounded_rect(SDL_Renderer *renderer, SDL_Rect rect, i32 radius, SDL_Color color);
// Fungsi bantu untuk membuat texture menu (Play, Quit)
void create_menu_texture(SDL_Renderer *renderer, GameData *game);
// Fungsi bantu untuk membuat texture retry (Back To Menu, Score, Retry, Quit)
void create_retry_texture(SDL_Renderer *renderer, GameData *game);
// Fungsi bantu untuk membuat texture pause (Resume, Quit)
void create_pause_texture(SDL_Renderer *renderer, GameData *game);
// Fungsi bantu untuk membuat texture win (Back To Menu, Score, Retry, Quit) dengan tema kemenangan
void create_win_texture(SDL_Renderer *renderer, GameData *game);
// Fungsi bantu untuk mengecek apakah titik ada di dalam rect tombol
bool is_point_in_rect(i32 x, i32 y, SDL_Rect rect);
// Fungsi untuk mereset snake & fruit saja tanpa menghapus texture game (dipakai saat retry/back to menu)
void reset_snake_state(GameData *game);

// --- Fungsi-fungsi baru untuk keperluan caching texture ke file di folder aset ---

// Memastikan folder ASSET_DIR ada, kalau belum ada maka dibuat
void ensure_asset_dir(void);
// Mengecek apakah sebuah file sudah ada di disk
bool file_exists(const char *path);
// Meload texture dari file .bmp yang sudah pernah disimpan sebelumnya
SDL_Texture *load_texture_from_file(SDL_Renderer *renderer, const char *path);
// Menyimpan isi sebuah texture (yang sedang jadi render target) ke file .bmp
void save_texture_to_file(SDL_Renderer *renderer, SDL_Texture *texture, i32 w, i32 h, const char *path);

// Fungsi-fungsi "murni generate" (tanpa cek cache), dipisah dari initialize_textures
// supaya bisa dipanggil ulang kapanpun kita butuh generate dari nol
void create_bg_texture(SDL_Renderer *renderer, GameData *game);
void create_fruit_texture(SDL_Renderer *renderer, GameData *game);
void create_head_texture(SDL_Renderer *renderer, GameData *game);
void create_tongue_texture(SDL_Renderer *renderer, GameData *game);
void create_body_texture(SDL_Renderer *renderer, GameData *game);

// Macro untuk function overload tapi tidak typesafe
// #define NO_FUNC // #define GET_FUNC(arg1, arg2, arg3, arg4, FUNC_NAME, ...) FUNC_NAME
// #define make_body(...) GET_FUNC(__VA_ARGS__, make_body2, make_body1, NO_FUNC, NO_FUNC)(__VA_ARGS__)

// Sama tapi _Generic baru ada pada c11 ke atas (kalau pakai gcc bisa)
#define FIRST_ARG(arg1, ...) arg1
#define make_body(...) _Generic((FIRST_ARG(__VA_ARGS__)), \
    Snake *: make_body2,                                  \
    i32: make_body1)(__VA_ARGS__)

// Buat Grid agar ularnya selalu jalan di grid itu saja (pakai modulus kyknya) (Selesai)
// Gunakan linked list untuk menyambung kotak-kotak menjadi ular (Selesai)
// Pergerakan ular dari kiri ke kanan yang mustahil bisa di bypass dengan atas+kanan secara cepat
// Collision detection antara badan ular
// Spawn fruit tidak boleh koordinat bada maupun kepala ular (Selesai)
// Randomisasi spawn ular (selesai)
// Gunakan input buffer untuk menyimpan input yang masuk (Selesai)
// Buat pola tekstur background catur (Selesai)
// Buat tekstur game (1/2 selesai)
// Game Score (Selesai)
// Text untuk kalah sama main (Selesai)
// Caching texture statis ke folder aset (Selesai)
// Modularisasi kode (Penting)
// Cari bug penyebab latensi input game (Penting)

i32 main(i32 agrc, char **argv)
{
    SDL_Window *window;
    SDL_Renderer *renderer;

    if (SDL_Init(SDL_INIT_VIDEO) != 0)
    {
        SDL_Log("SDL gagal\n");
        exit(EXIT_FAILURE);
    }

    if (TTF_Init() != 0)
    {
        SDL_Log("TTF gagal\n");
        exit(EXIT_FAILURE);
    }

    window = SDL_CreateWindow("Game Window", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_SHOWN);

    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    initialize();

    // Cek kesiapan seluruh aset (load dari cache ATAU generate+simpan) SEBELUM
    // masuk ke game loop. Kalau ada yang gagal (misal folder aset tidak bisa
    // dibuat, atau font gagal dibuka), kita hentikan program dengan bersih di
    // sini, bukan memaksa loop gameplay berjalan dengan texture yang tidak lengkap.
    bool assets_ready = initialize_textures(renderer, &game);

    if (!assets_ready)
    {
        SDL_Log("Aset game gagal disiapkan, program dihentikan.\n");
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        free_memory();
        TTF_Quit();
        SDL_Quit();
        exit(EXIT_FAILURE);
    }

    u32 prev_time = 0;

    while (1)
    {
        u32 curr_time = SDL_GetTicks();

        // Poll input SETIAP frame (bukan hanya saat tick gerak), supaya input tidak pernah tertunda / ke-drop akibat delay antar tick gerak
        process_event(window, &game);

        if (game.game_state == GAME_QUIT)
        {
            break;
        }

        // Kalau sedang di menu, pause, over, atau win, jangan proses gerakan/collision, cukup render overlay-nya
        if (game.game_state == GAME_MENU || game.game_state == GAME_PAUSED ||
            game.game_state == GAME_OVER || game.game_state == GAME_WIN)
        {
            process_render(renderer, &game);
            continue;
        }

        if (curr_time - prev_time >= TIME_DELAY)
        {
            process_movement(&game.snake);
            process_collision(&game);
            prev_time = curr_time;
        }

        if (game.game_state == GAME_OVER || game.game_state == GAME_WIN)
        {
            process_render(renderer, &game);
            continue;
        }

        update_snake_pos(&game);
        process_render(renderer, &game);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    renderer = NULL;
    window = NULL;
    free_memory();
    TTF_Quit();
    SDL_Quit();
    exit(EXIT_SUCCESS);
}

bool is_point_in_rect(i32 x, i32 y, SDL_Rect rect)
{
    return (x >= rect.x && x <= rect.x + rect.w && y >= rect.y && y <= rect.y + rect.h);
}

// Mereset snake & fruit saja (tanpa menyentuh texture game sama sekali), dipakai untuk fitur Retry / Back To Menu
void reset_snake_state(GameData *game)
{
    Snake *curr = game->snake.next;
    while (curr)
    {
        Snake *next = curr->next;
        free(curr);
        curr = next;
    }
    game->snake.next = NULL;
    game->score = 0;

    game->snake.x = (rand() % (WINDOW_WIDTH / SNAKE_SIZE)) * SNAKE_SIZE;
    game->snake.y = (rand() % (WINDOW_HEIGHT / SNAKE_SIZE)) * SNAKE_SIZE;
    game->snake.w = SNAKE_SIZE;
    game->snake.h = SNAKE_SIZE;

    bool move_vertical = (rand() <= RAND_MAX / 2) ? 0 : 1; // Vertikal atau Horizontal

    if (move_vertical)
    {
        game->snake.m = (game->snake.y <= WINDOW_HEIGHT / 2) ? DOWN : UP;
    }
    else
    {
        game->snake.m = (game->snake.x <= WINDOW_WIDTH / 2) ? RIGHT : LEFT;
    }

    make_body(&game->snake, game->snake.x, game->snake.y, game->snake.m);
    make_body(&game->snake, game->snake.x, game->snake.y, game->snake.m);
    make_body(&game->snake, game->snake.x, game->snake.y, game->snake.m);

    update_snake_pos(game);
    spawn_fruit(game);

    // Bersihkan input buffer supaya sisa input lama tidak terbawa ke sesi baru
    input_buffer.front = 0;
    input_buffer.rear = 0;
}

void process_event(SDL_Window *window, GameData *game)
{
    SDL_Event event;

    while (SDL_PollEvent(&event))
    {
        switch (event.type)
        {
        case SDL_WINDOWEVENT_CLOSE:
            if (window)
            {
                game->game_state = GAME_QUIT;
                return;
            }
            break;

        case SDL_QUIT:
            game->game_state = GAME_QUIT;
            return;

        case SDL_MOUSEBUTTONDOWN:
            if (event.button.button == SDL_BUTTON_LEFT)
            {
                i32 mx = event.button.x;
                i32 my = event.button.y;

                if (game->game_state == GAME_MENU)
                {
                    if (is_point_in_rect(mx, my, btn_play.rect))
                    {
                        game->game_state = GAME_RUNNING;
                    }
                    else if (is_point_in_rect(mx, my, btn_menu_quit.rect))
                    {
                        game->game_state = GAME_QUIT;
                    }
                }
                else if (game->game_state == GAME_PAUSED)
                {
                    if (is_point_in_rect(mx, my, btn_resume.rect))
                    {
                        game->game_state = GAME_RUNNING;
                    }
                    else if (is_point_in_rect(mx, my, btn_pause_quit.rect))
                    {
                        game->game_state = GAME_QUIT;
                    }
                }
                else if (game->game_state == GAME_OVER)
                {
                    if (is_point_in_rect(mx, my, btn_back_to_menu.rect))
                    {
                        reset_snake_state(game);
                        game->game_state = GAME_MENU;
                    }
                    else if (is_point_in_rect(mx, my, btn_retry.rect))
                    {
                        reset_snake_state(game);
                        game->game_state = GAME_RUNNING;
                    }
                    else if (is_point_in_rect(mx, my, btn_retry_quit.rect))
                    {
                        game->game_state = GAME_QUIT;
                    }
                }
                else if (game->game_state == GAME_WIN)
                {
                    if (is_point_in_rect(mx, my, btn_win_back_to_menu.rect))
                    {
                        reset_snake_state(game);
                        game->game_state = GAME_MENU;
                    }
                    else if (is_point_in_rect(mx, my, btn_win_retry.rect))
                    {
                        reset_snake_state(game);
                        game->game_state = GAME_RUNNING;
                    }
                    else if (is_point_in_rect(mx, my, btn_win_quit.rect))
                    {
                        game->game_state = GAME_QUIT;
                    }
                }
            }
            break;

        case SDL_KEYDOWN:
            switch (event.key.keysym.sym)
            {
            case SDLK_ESCAPE:
                if (game->game_state == GAME_RUNNING)
                {
                    game->game_state = GAME_PAUSED;
                }
                else if (game->game_state == GAME_PAUSED)
                {
                    game->game_state = GAME_RUNNING;
                }
                return;
            case SDLK_UP:
            case SDLK_w:
                if (game->game_state == GAME_RUNNING)
                {
                    // Kalau buffer sedang kosong dan input berlawanan arah gerak sekarang, langsung abaikan di sini juga
                    // supaya tidak memenuhi antrian dengan input yang pasti bakal ditolak nanti (mengurangi delay efektif)
                    push_movement(&input_buffer, UP);
                }
                break;
            case SDLK_DOWN:
            case SDLK_s:
                if (game->game_state == GAME_RUNNING)
                {
                    push_movement(&input_buffer, DOWN);
                }
                break;
            case SDLK_LEFT:
            case SDLK_a:
                if (game->game_state == GAME_RUNNING)
                {
                    push_movement(&input_buffer, LEFT);
                }
                break;
            case SDLK_RIGHT:
            case SDLK_d:
                if (game->game_state == GAME_RUNNING)
                {
                    push_movement(&input_buffer, RIGHT);
                }
                break;
            }
            break;
        }
    }
}

void process_collision(GameData *game)
{
    if (game->snake.x == game->fruit.x && game->snake.y == game->fruit.y)
    {
        game->score++;
        spawn_fruit(game);
        make_body(&game->snake, game->snake.x, game->snake.y, game->snake.m);
    }

    if (game->snake.x <= 0)
    {
        game->snake.x = 0;
    }

    if (game->snake.x + SNAKE_SIZE >= WINDOW_WIDTH)
    {
        game->snake.x = WINDOW_WIDTH - SNAKE_SIZE;
    }

    if (game->snake.y <= 0)
    {
        game->snake.y = 0;
    }

    if (game->snake.y + SNAKE_SIZE >= WINDOW_HEIGHT)
    {
        game->snake.y = WINDOW_HEIGHT - SNAKE_SIZE;
    }

    Snake *curr = game->snake.next;

    while (curr)
    {
        if (curr->x == game->snake.x && curr->y == game->snake.y)
        {
            game->game_state = GAME_OVER;
            return;
        }
        curr = curr->next;
    }
}

void process_movement(Snake *snake)
{
    i32 prev_y = snake->y;
    i32 prev_x = snake->x;
    Movement prev_m = snake->m;

    // Ambil input TERBARU yang valid dari buffer, bukan cuma satu input paling depan.
    // Ini mengatasi kasus pemain menekan 2 tombol cepat berturut-turut (mis. UP lalu RIGHT)
    // sebelum tick gerak berikutnya jalan: tanpa ini, snake akan memproses UP dulu (kalau itu valid)
    // padahal pemain sebenarnya sudah berniat belok RIGHT setelahnya, sehingga terasa telat/nabrak.
    Movement next_move = NONE;
    Movement candidate;
    while ((candidate = pop_movement(&input_buffer)) != NONE)
    {
        bool is_reverse = (snake->m == UP && candidate == DOWN) ||
                           (snake->m == DOWN && candidate == UP) ||
                           (snake->m == LEFT && candidate == RIGHT) ||
                           (snake->m == RIGHT && candidate == LEFT);

        if (!is_reverse)
        {
            next_move = candidate;
        }
    }

    if (next_move != NONE)
    {
        snake->m = next_move;
    }

    if (snake->m == NONE)
    {
        return;
    }

    switch (snake->m)
    {
    case NONE:
        break;
    case UP:
        snake->y -= MOVEMENT_DISTANCE;
        break;
    case DOWN:
        snake->y += MOVEMENT_DISTANCE;
        break;
    case LEFT:
        snake->x -= MOVEMENT_DISTANCE;
        break;
    case RIGHT:
        snake->x += MOVEMENT_DISTANCE;
        break;
    }

    Snake *curr = snake->next;
    while (curr)
    {
        i32 temp_x = curr->x;
        i32 temp_y = curr->y;
        Movement temp_m = curr->m;

        curr->x = prev_x;
        curr->y = prev_y;
        curr->m = prev_m;

        prev_x = temp_x;
        prev_y = temp_y;
        prev_m = temp_m;

        curr = curr->next;
    }
}

void process_render(SDL_Renderer *renderer, GameData *game)
{
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    SDL_RenderCopy(renderer, game->game_texture.bg_texture, NULL, NULL);

    SDL_Rect fruit_location = {game->fruit.x, game->fruit.y, game->fruit.w, game->fruit.h};
    SDL_RenderCopy(renderer, game->game_texture.fruit_texture, NULL, &fruit_location);

    Snake *curr = game->snake.next;
    while (curr)
    {
        SDL_Rect body_location = {curr->x, curr->y, curr->w, curr->h};
        double body_angle = 0;

        switch (curr->m)
        {
        case UP:
            body_angle = 0;
            break;
        case RIGHT:
            body_angle = 90;
            break;
        case DOWN:
            body_angle = 180;
            break;
        case LEFT:
            body_angle = 270;
            break;
        default:
            break;
        }

        SDL_RenderCopyEx(renderer, game->game_texture.body_texture, NULL, &body_location, body_angle, NULL, SDL_FLIP_NONE);
        curr = curr->next;
    }

    double head_angle = 0;
    i32 tongue_x = game->snake.x;
    i32 tongue_y = game->snake.y;

    switch (game->snake.m)
    {
    case UP:
        head_angle = 0;
        tongue_y -= SNAKE_SIZE;
        break;
    case RIGHT:
        head_angle = 90;
        tongue_x += SNAKE_SIZE;
        break;
    case DOWN:
        head_angle = 180;
        tongue_y += SNAKE_SIZE;
        break;
    case LEFT:
        head_angle = 270;
        tongue_x -= SNAKE_SIZE;
        break;
    default:
        break;
    }

    u32 current_time = SDL_GetTicks();
    if (current_time % 1500 < 250 && game->snake.m != NONE)
    {
        SDL_Rect tongue_dest = {tongue_x, tongue_y, SNAKE_SIZE, SNAKE_SIZE};
        SDL_RenderCopyEx(renderer, game->game_texture.tongue_texture, NULL, &tongue_dest, head_angle, NULL, SDL_FLIP_NONE);
    }

    SDL_Rect head_dest = {game->snake.x, game->snake.y, game->snake.w, game->snake.h};
    SDL_RenderCopyEx(renderer, game->game_texture.head_texture, NULL, &head_dest, head_angle, NULL, SDL_FLIP_NONE);

    // Overlay texture menu di atas texture game apabila game_state adalah GAME_MENU
    if (game->game_state == GAME_MENU)
    {
        SDL_Rect menu_dest = {0, 0, WINDOW_WIDTH, WINDOW_HEIGHT};
        SDL_RenderCopy(renderer, game->game_texture.menu_texture, NULL, &menu_dest);
    }

    // Overlay texture pause di atas texture game apabila game_state adalah GAME_PAUSED
    if (game->game_state == GAME_PAUSED)
    {
        SDL_Rect pause_dest = {0, 0, WINDOW_WIDTH, WINDOW_HEIGHT};
        SDL_RenderCopy(renderer, game->game_texture.pause_texture, NULL, &pause_dest);
    }

    // Overlay texture retry di atas texture game apabila game_state adalah GAME_OVER
    if (game->game_state == GAME_OVER)
    {
        // Update dulu text score sebelum ditampilkan
        create_retry_texture(renderer, game);
        SDL_Rect retry_dest = {0, 0, WINDOW_WIDTH, WINDOW_HEIGHT};
        SDL_RenderCopy(renderer, game->game_texture.retry_texture, NULL, &retry_dest);
    }

    // Overlay texture win di atas texture game apabila game_state adalah GAME_WIN
    if (game->game_state == GAME_WIN)
    {
        // Update dulu text score sebelum ditampilkan
        create_win_texture(renderer, game);
        SDL_Rect win_dest = {0, 0, WINDOW_WIDTH, WINDOW_HEIGHT};
        SDL_RenderCopy(renderer, game->game_texture.win_texture, NULL, &win_dest);
    }

    SDL_RenderPresent(renderer);
}

// Fungsi untuk menggambar rectangle dengan rounded corner menggunakan kombinasi rect dan lingkaran (circle) sederhana
void draw_rounded_rect(SDL_Renderer *renderer, SDL_Rect rect, i32 radius, SDL_Color color)
{
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);

    // Rect tengah (horizontal, tanpa bagian pojok kiri-kanan)
    SDL_Rect center_h = {rect.x + radius, rect.y, rect.w - 2 * radius, rect.h};
    SDL_RenderFillRect(renderer, &center_h);

    // Rect kiri dan kanan (vertikal, tanpa bagian pojok atas-bawah)
    SDL_Rect center_v_left = {rect.x, rect.y + radius, radius, rect.h - 2 * radius};
    SDL_Rect center_v_right = {rect.x + rect.w - radius, rect.y + radius, radius, rect.h - 2 * radius};
    SDL_RenderFillRect(renderer, &center_v_left);
    SDL_RenderFillRect(renderer, &center_v_right);

    // 4 buah quarter-circle untuk pojok rounded
    i32 cx[4] = {rect.x + radius, rect.x + rect.w - radius, rect.x + radius, rect.x + rect.w - radius};
    i32 cy[4] = {rect.y + radius, rect.y + radius, rect.y + rect.h - radius, rect.y + rect.h - radius};

    for (i32 corner = 0; corner < 4; ++corner)
    {
        for (i32 w = 0; w < radius * 2; ++w)
        {
            for (i32 h = 0; h < radius * 2; ++h)
            {
                i32 dx = radius - w;
                i32 dy = radius - h;

                if ((dx * dx + dy * dy) <= (radius * radius))
                {
                    bool draw_this_corner = false;

                    if (corner == 0 && dx >= 0 && dy >= 0) draw_this_corner = true;      // kiri atas
                    else if (corner == 1 && dx <= 0 && dy >= 0) draw_this_corner = true; // kanan atas
                    else if (corner == 2 && dx >= 0 && dy <= 0) draw_this_corner = true; // kiri bawah
                    else if (corner == 3 && dx <= 0 && dy <= 0) draw_this_corner = true; // kanan bawah

                    if (draw_this_corner)
                    {
                        SDL_RenderDrawPoint(renderer, cx[corner] - radius + w, cy[corner] - radius + h);
                    }
                }
            }
        }
    }
}

// Menentukan rect tombol Play & Quit di menu. Dipanggil terpisah dari
// penggambaran texture, supaya posisi tombol selalu benar baik texture-nya
// digambar ulang maupun di-load dari file cache.
void layout_menu_buttons(void)
{
    i32 btn_w = WINDOW_WIDTH / 3;
    i32 btn_h = WINDOW_HEIGHT / 8;

    i32 btn_x = (WINDOW_WIDTH - btn_w) / 2;
    i32 play_y = WINDOW_HEIGHT / 2 - btn_h - 10;
    i32 quit_y = WINDOW_HEIGHT / 2 + 10;

    btn_play.rect = (SDL_Rect){btn_x, play_y, btn_w, btn_h};
    btn_menu_quit.rect = (SDL_Rect){btn_x, quit_y, btn_w, btn_h};
}

// Membuat texture menu (Play dan Quit) menyesuaikan ukuran window.
// Fungsi ini HANYA dipanggil kalau texture memang perlu digambar dari nol
// (belum ada file cache-nya). Asumsi: game->game_texture.menu_texture == NULL
// saat fungsi ini dipanggil (tidak ada destroy di sini, supaya tidak ada
// risiko double-free saat dipakai bersama alur caching).
void create_menu_texture(SDL_Renderer *renderer, GameData *game)
{
    game->game_texture.menu_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, WINDOW_WIDTH, WINDOW_HEIGHT);
    SDL_SetTextureBlendMode(game->game_texture.menu_texture, SDL_BLENDMODE_BLEND);
    SDL_SetRenderTarget(renderer, game->game_texture.menu_texture);

    // Overlay semi transparan gelap sebagai backdrop menu
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 160);
    SDL_RenderClear(renderer);

    i32 radius = (WINDOW_HEIGHT / 8) / 4;

    SDL_Color blue = {0, 102, 255, 255};
    SDL_Color white = {255, 255, 255, 255};

    // Tombol Play (biru, teks putih, rounded corner)
    draw_rounded_rect(renderer, btn_play.rect, radius, blue);

    SDL_Surface *play_surface = TTF_RenderUTF8_Blended(game->font, "PLAY", white);
    SDL_Texture *play_text = SDL_CreateTextureFromSurface(renderer, play_surface);
    SDL_Rect play_text_dest = {
        btn_play.rect.x + (btn_play.rect.w - play_surface->w) / 2,
        btn_play.rect.y + (btn_play.rect.h - play_surface->h) / 2,
        play_surface->w, play_surface->h};
    SDL_RenderCopy(renderer, play_text, NULL, &play_text_dest);
    SDL_FreeSurface(play_surface);
    SDL_DestroyTexture(play_text);

    // Tombol Quit (biru, teks putih, rounded corner)
    draw_rounded_rect(renderer, btn_menu_quit.rect, radius, blue);

    SDL_Surface *quit_surface = TTF_RenderUTF8_Blended(game->font, "QUIT", white);
    SDL_Texture *quit_text = SDL_CreateTextureFromSurface(renderer, quit_surface);
    SDL_Rect quit_text_dest = {
        btn_menu_quit.rect.x + (btn_menu_quit.rect.w - quit_surface->w) / 2,
        btn_menu_quit.rect.y + (btn_menu_quit.rect.h - quit_surface->h) / 2,
        quit_surface->w, quit_surface->h};
    SDL_RenderCopy(renderer, quit_text, NULL, &quit_text_dest);
    SDL_FreeSurface(quit_surface);
    SDL_DestroyTexture(quit_text);

    SDL_SetRenderTarget(renderer, NULL);
}

// Membuat texture retry (Back To Menu, Score, Retry, Quit) menyesuaikan ukuran window
void create_retry_texture(SDL_Renderer *renderer, GameData *game)
{
    if (game->game_texture.retry_texture)
    {
        SDL_DestroyTexture(game->game_texture.retry_texture);
    }

    game->game_texture.retry_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, WINDOW_WIDTH, WINDOW_HEIGHT);
    SDL_SetTextureBlendMode(game->game_texture.retry_texture, SDL_BLENDMODE_BLEND);
    SDL_SetRenderTarget(renderer, game->game_texture.retry_texture);

    // Overlay semi transparan gelap sebagai backdrop retry
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 160);
    SDL_RenderClear(renderer);

    SDL_Color blue = {0, 102, 255, 255};
    SDL_Color white = {255, 255, 255, 255};

    // Text Score di bagian atas
    char score_buffer[32];
    snprintf(score_buffer, sizeof(score_buffer), "Score: %d", game->score);
    SDL_Surface *score_surface = TTF_RenderUTF8_Blended(game->font, score_buffer, white);
    SDL_Texture *score_text = SDL_CreateTextureFromSurface(renderer, score_surface);
    SDL_Rect score_dest = {
        (WINDOW_WIDTH - score_surface->w) / 2,
        WINDOW_HEIGHT / 6,
        score_surface->w, score_surface->h};
    SDL_RenderCopy(renderer, score_text, NULL, &score_dest);
    SDL_FreeSurface(score_surface);
    SDL_DestroyTexture(score_text);

    i32 btn_w = WINDOW_WIDTH / 2;
    i32 btn_h = WINDOW_HEIGHT / 10;
    i32 radius = btn_h / 4;
    i32 btn_x = (WINDOW_WIDTH - btn_w) / 2;
    i32 gap = 10;

    i32 back_y = WINDOW_HEIGHT / 3;
    i32 retry_y = back_y + btn_h + gap;
    i32 quit_y = retry_y + btn_h + gap;

    btn_back_to_menu.rect = (SDL_Rect){btn_x, back_y, btn_w, btn_h};
    btn_retry.rect = (SDL_Rect){btn_x, retry_y, btn_w, btn_h};
    btn_retry_quit.rect = (SDL_Rect){btn_x, quit_y, btn_w, btn_h};

    // Tombol Back To Menu (biru, teks putih, rounded corner)
    draw_rounded_rect(renderer, btn_back_to_menu.rect, radius, blue);
    SDL_Surface *back_surface = TTF_RenderUTF8_Blended(game->font, "BACK TO MENU", white);
    SDL_Texture *back_text = SDL_CreateTextureFromSurface(renderer, back_surface);
    SDL_Rect back_text_dest = {
        btn_back_to_menu.rect.x + (btn_back_to_menu.rect.w - back_surface->w) / 2,
        btn_back_to_menu.rect.y + (btn_back_to_menu.rect.h - back_surface->h) / 2,
        back_surface->w, back_surface->h};
    SDL_RenderCopy(renderer, back_text, NULL, &back_text_dest);
    SDL_FreeSurface(back_surface);
    SDL_DestroyTexture(back_text);

    // Tombol Retry (biru, teks putih, rounded corner)
    draw_rounded_rect(renderer, btn_retry.rect, radius, blue);
    SDL_Surface *retry_surface = TTF_RenderUTF8_Blended(game->font, "RETRY", white);
    SDL_Texture *retry_text = SDL_CreateTextureFromSurface(renderer, retry_surface);
    SDL_Rect retry_text_dest = {
        btn_retry.rect.x + (btn_retry.rect.w - retry_surface->w) / 2,
        btn_retry.rect.y + (btn_retry.rect.h - retry_surface->h) / 2,
        retry_surface->w, retry_surface->h};
    SDL_RenderCopy(renderer, retry_text, NULL, &retry_text_dest);
    SDL_FreeSurface(retry_surface);
    SDL_DestroyTexture(retry_text);

    // Tombol Quit (biru, teks putih, rounded corner)
    draw_rounded_rect(renderer, btn_retry_quit.rect, radius, blue);
    SDL_Surface *quit_surface = TTF_RenderUTF8_Blended(game->font, "QUIT", white);
    SDL_Texture *quit_text = SDL_CreateTextureFromSurface(renderer, quit_surface);
    SDL_Rect quit_text_dest = {
        btn_retry_quit.rect.x + (btn_retry_quit.rect.w - quit_surface->w) / 2,
        btn_retry_quit.rect.y + (btn_retry_quit.rect.h - quit_surface->h) / 2,
        quit_surface->w, quit_surface->h};
    SDL_RenderCopy(renderer, quit_text, NULL, &quit_text_dest);
    SDL_FreeSurface(quit_surface);
    SDL_DestroyTexture(quit_text);

    SDL_SetRenderTarget(renderer, NULL);
}

// Menentukan rect tombol Resume & Quit di layar pause. Dipisah dari
// penggambaran texture dengan alasan yang sama seperti layout_menu_buttons.
void layout_pause_buttons(void)
{
    i32 btn_w = WINDOW_WIDTH / 3;
    i32 btn_h = WINDOW_HEIGHT / 8;

    i32 btn_x = (WINDOW_WIDTH - btn_w) / 2;
    i32 resume_y = WINDOW_HEIGHT / 2 - btn_h - 10;
    i32 quit_y = WINDOW_HEIGHT / 2 + 10;

    btn_resume.rect = (SDL_Rect){btn_x, resume_y, btn_w, btn_h};
    btn_pause_quit.rect = (SDL_Rect){btn_x, quit_y, btn_w, btn_h};
}

// Membuat texture pause (Resume, Quit) menyesuaikan ukuran window.
// Sama seperti create_menu_texture: HANYA dipanggil saat texture memang
// perlu digambar dari nol, tanpa destroy internal.
void create_pause_texture(SDL_Renderer *renderer, GameData *game)
{
    game->game_texture.pause_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, WINDOW_WIDTH, WINDOW_HEIGHT);
    SDL_SetTextureBlendMode(game->game_texture.pause_texture, SDL_BLENDMODE_BLEND);
    SDL_SetRenderTarget(renderer, game->game_texture.pause_texture);

    // Overlay semi transparan gelap sebagai backdrop pause
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 160);
    SDL_RenderClear(renderer);

    SDL_Color blue = {0, 102, 255, 255};
    SDL_Color white = {255, 255, 255, 255};

    // Text "PAUSED" di bagian atas
    SDL_Surface *paused_surface = TTF_RenderUTF8_Blended(game->font, "PAUSED", white);
    SDL_Texture *paused_text = SDL_CreateTextureFromSurface(renderer, paused_surface);
    SDL_Rect paused_dest = {
        (WINDOW_WIDTH - paused_surface->w) / 2,
        WINDOW_HEIGHT / 4,
        paused_surface->w, paused_surface->h};
    SDL_RenderCopy(renderer, paused_text, NULL, &paused_dest);
    SDL_FreeSurface(paused_surface);
    SDL_DestroyTexture(paused_text);

    // btn_resume.rect dan btn_pause_quit.rect sudah diisi lebih dulu oleh
    // layout_pause_buttons() (dipanggil dari initialize_textures), jadi di sini
    // tinggal dipakai untuk menggambar saja.
    i32 radius = (WINDOW_HEIGHT / 8) / 4;

    // Tombol Resume (biru, teks putih, rounded corner)
    draw_rounded_rect(renderer, btn_resume.rect, radius, blue);
    SDL_Surface *resume_surface = TTF_RenderUTF8_Blended(game->font, "RESUME", white);
    SDL_Texture *resume_text = SDL_CreateTextureFromSurface(renderer, resume_surface);
    SDL_Rect resume_text_dest = {
        btn_resume.rect.x + (btn_resume.rect.w - resume_surface->w) / 2,
        btn_resume.rect.y + (btn_resume.rect.h - resume_surface->h) / 2,
        resume_surface->w, resume_surface->h};
    SDL_RenderCopy(renderer, resume_text, NULL, &resume_text_dest);
    SDL_FreeSurface(resume_surface);
    SDL_DestroyTexture(resume_text);

    // Tombol Quit (biru, teks putih, rounded corner)
    draw_rounded_rect(renderer, btn_pause_quit.rect, radius, blue);
    SDL_Surface *quit_surface = TTF_RenderUTF8_Blended(game->font, "QUIT", white);
    SDL_Texture *quit_text = SDL_CreateTextureFromSurface(renderer, quit_surface);
    SDL_Rect quit_text_dest = {
        btn_pause_quit.rect.x + (btn_pause_quit.rect.w - quit_surface->w) / 2,
        btn_pause_quit.rect.y + (btn_pause_quit.rect.h - quit_surface->h) / 2,
        quit_surface->w, quit_surface->h};
    SDL_RenderCopy(renderer, quit_text, NULL, &quit_text_dest);
    SDL_FreeSurface(quit_surface);
    SDL_DestroyTexture(quit_text);

    SDL_SetRenderTarget(renderer, NULL);
}

// Membuat texture win (Back To Menu, Score, Retry, Quit) dengan tema kemenangan, menyesuaikan ukuran window
void create_win_texture(SDL_Renderer *renderer, GameData *game)
{
    if (game->game_texture.win_texture)
    {
        SDL_DestroyTexture(game->game_texture.win_texture);
    }

    game->game_texture.win_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, WINDOW_WIDTH, WINDOW_HEIGHT);
    SDL_SetTextureBlendMode(game->game_texture.win_texture, SDL_BLENDMODE_BLEND);
    SDL_SetRenderTarget(renderer, game->game_texture.win_texture);

    // Overlay semi transparan gelap kehijauan sebagai backdrop win (beda dari retry supaya terasa merayakan)
    SDL_SetRenderDrawColor(renderer, 10, 60, 20, 170);
    SDL_RenderClear(renderer);

    SDL_Color blue = {0, 102, 255, 255};
    SDL_Color white = {255, 255, 255, 255};
    SDL_Color gold = {255, 215, 0, 255};

    // Text "YOU WIN!" di bagian atas dengan warna gold supaya terasa berbeda dari game over
    SDL_Surface *win_surface = TTF_RenderUTF8_Blended(game->font, "YOU WIN!", gold);
    SDL_Texture *win_text = SDL_CreateTextureFromSurface(renderer, win_surface);
    SDL_Rect win_dest = {
        (WINDOW_WIDTH - win_surface->w) / 2,
        WINDOW_HEIGHT / 8,
        win_surface->w, win_surface->h};
    SDL_RenderCopy(renderer, win_text, NULL, &win_dest);
    SDL_FreeSurface(win_surface);
    SDL_DestroyTexture(win_text);

    // Text Score di bawah judul
    char score_buffer[32];
    snprintf(score_buffer, sizeof(score_buffer), "Score: %d", game->score);
    SDL_Surface *score_surface = TTF_RenderUTF8_Blended(game->font, score_buffer, white);
    SDL_Texture *score_text = SDL_CreateTextureFromSurface(renderer, score_surface);
    SDL_Rect score_dest = {
        (WINDOW_WIDTH - score_surface->w) / 2,
        WINDOW_HEIGHT / 8 + win_surface->h + 10,
        score_surface->w, score_surface->h};
    SDL_RenderCopy(renderer, score_text, NULL, &score_dest);
    SDL_FreeSurface(score_surface);
    SDL_DestroyTexture(score_text);

    i32 btn_w = WINDOW_WIDTH / 2;
    i32 btn_h = WINDOW_HEIGHT / 10;
    i32 radius = btn_h / 4;
    i32 btn_x = (WINDOW_WIDTH - btn_w) / 2;
    i32 gap = 10;

    i32 back_y = WINDOW_HEIGHT / 2 - btn_h / 2;
    i32 retry_y = back_y + btn_h + gap;
    i32 quit_y = retry_y + btn_h + gap;

    btn_win_back_to_menu.rect = (SDL_Rect){btn_x, back_y, btn_w, btn_h};
    btn_win_retry.rect = (SDL_Rect){btn_x, retry_y, btn_w, btn_h};
    btn_win_quit.rect = (SDL_Rect){btn_x, quit_y, btn_w, btn_h};

    // Tombol Back To Menu (biru, teks putih, rounded corner)
    draw_rounded_rect(renderer, btn_win_back_to_menu.rect, radius, blue);
    SDL_Surface *back_surface = TTF_RenderUTF8_Blended(game->font, "BACK TO MENU", white);
    SDL_Texture *back_text = SDL_CreateTextureFromSurface(renderer, back_surface);
    SDL_Rect back_text_dest = {
        btn_win_back_to_menu.rect.x + (btn_win_back_to_menu.rect.w - back_surface->w) / 2,
        btn_win_back_to_menu.rect.y + (btn_win_back_to_menu.rect.h - back_surface->h) / 2,
        back_surface->w, back_surface->h};
    SDL_RenderCopy(renderer, back_text, NULL, &back_text_dest);
    SDL_FreeSurface(back_surface);
    SDL_DestroyTexture(back_text);

    // Tombol Retry (biru, teks putih, rounded corner)
    draw_rounded_rect(renderer, btn_win_retry.rect, radius, blue);
    SDL_Surface *retry_surface = TTF_RenderUTF8_Blended(game->font, "RETRY", white);
    SDL_Texture *retry_text = SDL_CreateTextureFromSurface(renderer, retry_surface);
    SDL_Rect retry_text_dest = {
        btn_win_retry.rect.x + (btn_win_retry.rect.w - retry_surface->w) / 2,
        btn_win_retry.rect.y + (btn_win_retry.rect.h - retry_surface->h) / 2,
        retry_surface->w, retry_surface->h};
    SDL_RenderCopy(renderer, retry_text, NULL, &retry_text_dest);
    SDL_FreeSurface(retry_surface);
    SDL_DestroyTexture(retry_text);

    // Tombol Quit (biru, teks putih, rounded corner)
    draw_rounded_rect(renderer, btn_win_quit.rect, radius, blue);
    SDL_Surface *quit_surface = TTF_RenderUTF8_Blended(game->font, "QUIT", white);
    SDL_Texture *quit_text = SDL_CreateTextureFromSurface(renderer, quit_surface);
    SDL_Rect quit_text_dest = {
        btn_win_quit.rect.x + (btn_win_quit.rect.w - quit_surface->w) / 2,
        btn_win_quit.rect.y + (btn_win_quit.rect.h - quit_surface->h) / 2,
        quit_surface->w, quit_surface->h};
    SDL_RenderCopy(renderer, quit_text, NULL, &quit_text_dest);
    SDL_FreeSurface(quit_surface);
    SDL_DestroyTexture(quit_text);

    SDL_SetRenderTarget(renderer, NULL);
}

// --- Implementasi fungsi-fungsi caching texture ---

void ensure_asset_dir(void)
{
    struct stat st = {0};
    if (stat(ASSET_DIR, &st) == -1)
    {
        if (MKDIR(ASSET_DIR) != 0)
        {
            SDL_Log("Gagal membuat folder %s\n", ASSET_DIR);
        }
    }
}

bool file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f)
    {
        fclose(f);
        return true;
    }
    return false;
}

// Load texture dari file .bmp yang sudah pernah disimpan. File BMP yang disimpan lewat
// save_texture_to_file membawa channel alpha (ekstensi SDL2), jadi transparansinya tetap
// terjaga selama di-load lewat SDL_LoadBMP + SDL_CreateTextureFromSurface seperti di bawah ini.
SDL_Texture *load_texture_from_file(SDL_Renderer *renderer, const char *path)
{
    SDL_Surface *surface = SDL_LoadBMP(path);
    if (!surface)
    {
        SDL_Log("Gagal load texture dari %s: %s\n", path, SDL_GetError());
        return NULL;
    }

    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);

    if (texture)
    {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    }
    else
    {
        SDL_Log("Gagal membuat texture dari surface %s: %s\n", path, SDL_GetError());
    }

    return texture;
}

// Membaca isi sebuah texture (dengan cara menjadikannya render target sementara) lalu
// menyimpannya sebagai file .bmp di path yang diberikan.
void save_texture_to_file(SDL_Renderer *renderer, SDL_Texture *texture, i32 w, i32 h, const char *path)
{
    if (!texture)
    {
        return;
    }

    SDL_Texture *prev_target = SDL_GetRenderTarget(renderer);

    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA8888);
    if (!surface)
    {
        SDL_Log("Gagal membuat surface untuk %s: %s\n", path, SDL_GetError());
        return;
    }

    SDL_SetRenderTarget(renderer, texture);
    if (SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_RGBA8888, surface->pixels, surface->pitch) != 0)
    {
        SDL_Log("Gagal membaca pixel texture untuk %s: %s\n", path, SDL_GetError());
        SDL_FreeSurface(surface);
        SDL_SetRenderTarget(renderer, prev_target);
        return;
    }

    if (SDL_SaveBMP(surface, path) != 0)
    {
        SDL_Log("Gagal menyimpan texture ke %s: %s\n", path, SDL_GetError());
    }

    SDL_FreeSurface(surface);
    SDL_SetRenderTarget(renderer, prev_target);
}

// --- Fungsi generate murni (dipisah dari initialize_textures agar bisa dipanggil ulang) ---

void create_bg_texture(SDL_Renderer *renderer, GameData *game)
{
    game->game_texture.bg_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, WINDOW_WIDTH, WINDOW_HEIGHT);
    SDL_SetRenderTarget(renderer, game->game_texture.bg_texture);
    for (i32 y = 0; y < WINDOW_HEIGHT / SNAKE_SIZE; ++y)
    {
        for (i32 x = 0; x < WINDOW_WIDTH / SNAKE_SIZE; ++x)
        {
            if ((x + y) % 2 == 0)
                SDL_SetRenderDrawColor(renderer, 110, 190, 70, 255);
            else
                SDL_SetRenderDrawColor(renderer, 120, 200, 80, 255);

            SDL_Rect tile = {x * SNAKE_SIZE, y * SNAKE_SIZE, SNAKE_SIZE, SNAKE_SIZE};
            SDL_RenderFillRect(renderer, &tile);
        }
    }
}

void create_fruit_texture(SDL_Renderer *renderer, GameData *game)
{
    game->game_texture.fruit_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, SNAKE_SIZE, SNAKE_SIZE);
    SDL_SetTextureBlendMode(game->game_texture.fruit_texture, SDL_BLENDMODE_BLEND);
    SDL_SetRenderTarget(renderer, game->game_texture.fruit_texture);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);

    SDL_Rect tomato = {6, 6, 28, 28};
    SDL_SetRenderDrawColor(renderer, 220, 20, 60, 255);
    SDL_RenderFillRect(renderer, &tomato);
    SDL_Rect leaf1 = {18, 10, 4, 20};
    SDL_Rect leaf2 = {10, 18, 20, 4};
    SDL_SetRenderDrawColor(renderer, 34, 139, 34, 255);
    SDL_RenderFillRect(renderer, &leaf1);
    SDL_RenderFillRect(renderer, &leaf2);
}

void create_head_texture(SDL_Renderer *renderer, GameData *game)
{
    game->game_texture.head_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, SNAKE_SIZE, SNAKE_SIZE);
    SDL_SetTextureBlendMode(game->game_texture.head_texture, SDL_BLENDMODE_BLEND);
    SDL_SetRenderTarget(renderer, game->game_texture.head_texture);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);

    SDL_Rect head = {0, 0, 40, 40};
    SDL_SetRenderDrawColor(renderer, 0, 102, 255, 255);
    SDL_RenderFillRect(renderer, &head);

    SDL_Rect left_eye = {2, 15, 8, 8};
    SDL_Rect right_eye = {30, 15, 8, 8};
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderFillRect(renderer, &left_eye);
    SDL_RenderFillRect(renderer, &right_eye);
}

void create_tongue_texture(SDL_Renderer *renderer, GameData *game)
{
    game->game_texture.tongue_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, SNAKE_SIZE, SNAKE_SIZE);
    SDL_SetTextureBlendMode(game->game_texture.tongue_texture, SDL_BLENDMODE_BLEND);
    SDL_SetRenderTarget(renderer, game->game_texture.tongue_texture);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);

    SDL_Rect tongue_stem = {18, 26, 4, 14};
    SDL_Rect tongue_conn_L = {16, 22, 2, 4};
    SDL_Rect tongue_conn_R = {22, 22, 2, 4};
    SDL_Rect tongue_fork_L = {14, 14, 2, 8};
    SDL_Rect tongue_fork_R = {24, 14, 2, 8};

    SDL_SetRenderDrawColor(renderer, 255, 50, 50, 255);
    SDL_RenderFillRect(renderer, &tongue_stem);
    SDL_RenderFillRect(renderer, &tongue_conn_L);
    SDL_RenderFillRect(renderer, &tongue_conn_R);
    SDL_RenderFillRect(renderer, &tongue_fork_L);
    SDL_RenderFillRect(renderer, &tongue_fork_R);
}

void create_body_texture(SDL_Renderer *renderer, GameData *game)
{
    game->game_texture.body_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, SNAKE_SIZE, SNAKE_SIZE);
    SDL_SetTextureBlendMode(game->game_texture.body_texture, SDL_BLENDMODE_BLEND);
    SDL_SetRenderTarget(renderer, game->game_texture.body_texture);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);

    SDL_Rect body_base = {0, 0, 40, 40};
    SDL_SetRenderDrawColor(renderer, 0, 102, 255, 255);
    SDL_RenderFillRect(renderer, &body_base);
}

// Menyiapkan SATU texture: load dari cache kalau ada, generate+simpan kalau tidak.
// Mengembalikan true kalau di akhir proses texture_ptr terisi (siap dipakai),
// false kalau gagal total (baik load maupun generate sama-sama gagal).
static bool prepare_static_texture(SDL_Renderer *renderer, GameData *game, SDL_Texture **texture_ptr,
                                    const char *path, i32 w, i32 h,
                                    void (*create_fn)(SDL_Renderer *, GameData *))
{
    *texture_ptr = NULL;

    if (file_exists(path))
    {
        *texture_ptr = load_texture_from_file(renderer, path);
    }

    if (*texture_ptr)
    {
        return true; // berhasil load dari cache, tidak perlu generate
    }

    // Belum ada cache (atau gagal dibaca) -> generate dari nol, lalu simpan
    create_fn(renderer, game);
    if (!*texture_ptr)
    {
        return false; // generate pun gagal, ini kondisi fatal
    }

    save_texture_to_file(renderer, *texture_ptr, w, h, path);
    return true;
}

// Menyiapkan seluruh aset (texture + font) yang dibutuhkan game.
// Mengembalikan true HANYA kalau semua aset berhasil disiapkan (baik lewat
// load dari file cache maupun lewat generate). Kalau ada satu saja yang gagal,
// fungsi ini langsung mengembalikan false dan TIDAK melanjutkan ke aset
// berikutnya -- caller (main) yang memutuskan apa yang dilakukan selanjutnya,
// bukan fungsi ini memaksa lanjut dengan aset yang tidak lengkap.
bool initialize_textures(SDL_Renderer *renderer, GameData *game)
{
    bool ok = true;

    // Pastikan folder aset sudah ada sebelum kita coba baca/tulis file di dalamnya
    ensure_asset_dir();

    // --- Texture statis yang jarang berubah (background, fruit, head, tongue, body) ---
    ok = ok && prepare_static_texture(renderer, game, &game->game_texture.bg_texture,
                                       BG_TEXTURE_PATH, WINDOW_WIDTH, WINDOW_HEIGHT, create_bg_texture);
    ok = ok && prepare_static_texture(renderer, game, &game->game_texture.fruit_texture,
                                       FRUIT_TEXTURE_PATH, SNAKE_SIZE, SNAKE_SIZE, create_fruit_texture);
    ok = ok && prepare_static_texture(renderer, game, &game->game_texture.head_texture,
                                       HEAD_TEXTURE_PATH, SNAKE_SIZE, SNAKE_SIZE, create_head_texture);
    ok = ok && prepare_static_texture(renderer, game, &game->game_texture.tongue_texture,
                                       TONGUE_TEXTURE_PATH, SNAKE_SIZE, SNAKE_SIZE, create_tongue_texture);
    ok = ok && prepare_static_texture(renderer, game, &game->game_texture.body_texture,
                                       BODY_TEXTURE_PATH, SNAKE_SIZE, SNAKE_SIZE, create_body_texture);

    if (!ok)
    {
        SDL_SetRenderTarget(renderer, NULL);
        return false;
    }

    // --- Font ---
    game->font = TTF_OpenFont("C:/Windows/Fonts/consolab.ttf", 24);
    if (!game->font)
    {
        SDL_Log("Gagal membuka font: %s\n", TTF_GetError());
        SDL_SetRenderTarget(renderer, NULL);
        return false;
    }

    // --- Menu & pause: posisi tombol ditentukan dulu (tidak bergantung texture),
    // baru texture-nya disiapkan lewat jalur cache yang sama seperti di atas ---
    layout_menu_buttons();
    ok = ok && prepare_static_texture(renderer, game, &game->game_texture.menu_texture,
                                       MENU_TEXTURE_PATH, WINDOW_WIDTH, WINDOW_HEIGHT, create_menu_texture);

    layout_pause_buttons();
    ok = ok && prepare_static_texture(renderer, game, &game->game_texture.pause_texture,
                                       PAUSE_TEXTURE_PATH, WINDOW_WIDTH, WINDOW_HEIGHT, create_pause_texture);

    if (!ok)
    {
        SDL_SetRenderTarget(renderer, NULL);
        return false;
    }

    // --- Retry & win: sengaja TIDAK di-cache karena isinya menampilkan skor
    // yang berubah-ubah tiap sesi. Tetap dibuat dinamis seperti semula. ---
    game->game_texture.retry_texture = NULL;
    create_retry_texture(renderer, game);

    game->game_texture.win_texture = NULL;
    create_win_texture(renderer, game);

    SDL_SetRenderTarget(renderer, NULL);

    if (!game->game_texture.retry_texture || !game->game_texture.win_texture)
    {
        return false;
    }

    return true;
}

void initialize()
{
    srand(time(NULL));

    game.snake.x = (rand() % (WINDOW_WIDTH / SNAKE_SIZE)) * SNAKE_SIZE;
    game.snake.y = (rand() % (WINDOW_HEIGHT / SNAKE_SIZE)) * SNAKE_SIZE;
    game.snake.w = SNAKE_SIZE;
    game.snake.h = SNAKE_SIZE;

    bool move_vertical = (rand() <= RAND_MAX / 2) ? 0 : 1; // Vertikal atau Horizontal

    if (move_vertical)
    {
        game.snake.m = (game.snake.y <= WINDOW_HEIGHT / 2) ? DOWN : UP;
    }
    else
    {
        game.snake.m = (game.snake.x <= WINDOW_WIDTH / 2) ? RIGHT : LEFT;
    }

    make_body(&game.snake, game.snake.x, game.snake.y, game.snake.m);
    make_body(&game.snake, game.snake.x, game.snake.y, game.snake.m);
    make_body(&game.snake, game.snake.x, game.snake.y, game.snake.m);

    spawn_fruit(&game);

    // Nilai default 0 (GAME_MENU) apabila baru dimulai, menu akan muncul dan semua process berhenti
    game.game_state = GAME_MENU;
    game.score = 0;
}

Snake *make_body1(const i32 x, const i32 y, const u32 movement)
{
    Snake *body = malloc(sizeof(Snake));

    body->x = x;
    body->y = y;

    switch (movement)
    {
    case UP:
        body->y += SNAKE_SIZE;
        break;
    case DOWN:
        body->y -= SNAKE_SIZE;
        break;
    case LEFT:
        body->x += SNAKE_SIZE;
        break;
    case RIGHT:
        body->x -= SNAKE_SIZE;
        break;
    }
    body->w = SNAKE_SIZE;
    body->h = SNAKE_SIZE;
    body->m = movement;
    body->next = NULL;

    return body;
}

void make_body2(Snake *head, const i32 x, const i32 y, u32 movement)
{
    Snake *body = make_body(x, y, movement);

    body->next = head->next;
    head->next = body;
}

void update_snake_pos(GameData *game)
{
    Snake *curr = &game->snake;
    game->snake_len = 0;
    while (curr)
    {
        position[game->snake_len] = (Snake_Pos){.x = curr->x, .y = curr->y};
        curr = curr->next;
        ++game->snake_len;
    }
}

void spawn_fruit(GameData *game)
{
    if (game->snake_len == MAX_SNAKE_LENGTH - 1)
    {
        game->game_state = GAME_WIN;
        return;
    }

    bool valid_fruit_pos = false;

    while (!valid_fruit_pos)
    {
        game->fruit.x = (rand() % (WINDOW_WIDTH / FRUIT_SIZE)) * FRUIT_SIZE;
        game->fruit.y = (rand() % (WINDOW_HEIGHT / FRUIT_SIZE)) * FRUIT_SIZE;

        valid_fruit_pos = true;

        for (size_t i = 0; i < game->snake_len; i++)
        {
            if (position[i].x == game->fruit.x && position[i].y == game->fruit.y)
            {
                valid_fruit_pos = false;
            }
        }
    }

    game->fruit.w = FRUIT_SIZE;
    game->fruit.h = FRUIT_SIZE;
}

void free_memory()
{
    game.score = 0;

    SDL_DestroyTexture(game.game_texture.bg_texture);
    SDL_DestroyTexture(game.game_texture.fruit_texture);
    SDL_DestroyTexture(game.game_texture.head_texture);
    SDL_DestroyTexture(game.game_texture.body_texture);
    SDL_DestroyTexture(game.game_texture.tongue_texture);
    SDL_DestroyTexture(game.game_texture.menu_texture);
    SDL_DestroyTexture(game.game_texture.retry_texture);
    SDL_DestroyTexture(game.game_texture.pause_texture);
    SDL_DestroyTexture(game.game_texture.win_texture);
    game.game_texture.bg_texture = NULL;
    game.game_texture.fruit_texture = NULL;
    game.game_texture.head_texture = NULL;
    game.game_texture.body_texture = NULL;
    game.game_texture.tongue_texture = NULL;
    game.game_texture.menu_texture = NULL;
    game.game_texture.retry_texture = NULL;
    game.game_texture.pause_texture = NULL;
    game.game_texture.win_texture = NULL;

    Snake *curr = game.snake.next;

    while (curr)
    {
        Snake *next = curr->next;
        free(curr);
        curr = next;
    }
    game.snake.next = NULL;
}
