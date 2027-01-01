#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <stdbool.h>

#define CELL_SIZE 30

typedef struct{
    int height; //目前選擇的地圖高度
    int width; //目前選擇的地圖寬度
    bool confirmed;
    Rectangle height_minus, height_plus;
    Rectangle width_minus, width_plus;
    Rectangle confirm_button;
} SizeSelectUI;

typedef enum{
    Booster_None = 0,
    Booster_Speed,
    Booster_Size_Reducer,
    Booster_Extra_Life
} BoosterType;

//將所有遊戲狀態組合在 GameState 這個結構中
typedef struct{
    BoosterType last_booster;
    char** map;
    int hud_height; //資訊列高度
    int height, width; //遊戲螢幕高,寬
    int x_movement; //水平移動方向(-1:左，0:不動，1:右)
    int y_movement; //垂直移動方向(-1:上，0:不動，1:下)
    int* snakeX, * snakeY; //記錄蛇每一節身體的 X, Y 座標(0 是頭)
    int historyX[64], historyY[64]; //蛇頭走過的歷史 X,Y 座標
    int history_count; //目前歷史步數
    int snake_capacity; //目前已配置的容量上限
    int snake_length; //蛇目前的長度
    int current_score, target_score;
    int food_point;
    int lives;
    int level, max_level;
    int booster_probability; //目前關卡的道具生成機率
    double level_notice_timer; //顯示切關提示的剩餘秒數
    double speed_timer; //道具加速的剩餘秒數
    double slow_timer; //扣命後緩衝減速的剩餘秒數
    double moveTimer; //自從蛇上次走了一步之後過了多久
    double base_moveInterval; //(原本)蛇每走一步要等多久
    double moveInterval; //(加速後)蛇每走一步要等多久
    bool is_game_start;
    bool is_paused;
    bool is_game_over;
    bool is_game_win;
    bool should_exit;
    Rectangle start_button, restart_button, exit_button;
} GameState;

void draw_button(Rectangle r, const char* label, Color fill);
bool map_size_setting(int* out_height, int* out_width);
char** map_create(int height, int width);
void map_free(int height, char** map);
bool snake_malloc(GameState* gamestate, int capacity);
void snake_free(GameState* gamestate);
bool snake_capacity_check(GameState* gamestate, int needed);
int hud_height_calculation(int height, int width);
void level_setting(GameState* gamestate);
void initialize_game(GameState* gamestate, int hud_height, int height, int width);
bool is_on_snake(GameState* gamestate, int x, int y);
int count_open_neighbor(GameState* gamestate, int x, int y);
bool find_empty_cell(GameState* gamestate, int* out_x, int* out_y, bool last_resort, bool avoid_safe_zone);
void ensure_food_access(GameState* gamestate, int x, int y);
void generate_food(GameState* gamestate);
void generate_booster(GameState* gamestate);
void snakestate(GameState* gamestate, double frameInterval);
void redirect(GameState* gamestate);
void rewind_snake(GameState* gamestate, int backsteps);
void collision_and_life(GameState* gamestate, int nextX, int nextY);
void navigation_control(GameState* gamestate);
void game_drawing(GameState* gamestate);
void hud_drawing(GameState* gamestate, int screen_width);

int main(void) {
    srand(time(0));

    //開啟 Raylib 尺寸設定視窗
    int height = 0, width = 0;
    if(map_size_setting(&height, &width) == false) return 0;

    //開啟 Raylib 正式遊戲視窗
    int hud_height = hud_height_calculation(height, width);
    InitWindow(width * CELL_SIZE, height * CELL_SIZE + hud_height, "Snake Game");
    SetTargetFPS(60); //每秒更新 60 幀

    //初始化遊戲狀態
    GameState gamestate = {};
    initialize_game(&gamestate, hud_height, height, width);

    while (WindowShouldClose() == false && gamestate.should_exit == false) {
        double frameInterval = GetFrameTime(); //距離上一幀過了幾秒
        if(gamestate.is_game_start == false){
            if((CheckCollisionPointRec(GetMousePosition(), gamestate.start_button) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
                IsKeyPressed(KEY_SPACE)){
                gamestate.is_game_start = true;
            }
        }
        else if(gamestate.is_game_over == false && gamestate.is_game_win == false){
            if(IsKeyPressed(KEY_P)){
                if(gamestate.is_paused == false){
                    //進入暫停，每次暫停扣 10 分
                    gamestate.is_paused = true;
                    gamestate.current_score -= 10;
                    if(gamestate.current_score < 0) gamestate.current_score = 0;
                }else{
                    //解除暫停
                    gamestate.is_paused = false;
                }
            }
            if(gamestate.is_paused == false){
                if(gamestate.level_notice_timer > 0.0){
                    gamestate.level_notice_timer -= frameInterval;
                    if(gamestate.level_notice_timer < 0.0) gamestate.level_notice_timer = 0.0;
                }
                navigation_control(&gamestate);
                snakestate(&gamestate, frameInterval);
            }
        }else{
            if((CheckCollisionPointRec(GetMousePosition(), gamestate.restart_button) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
                IsKeyPressed(KEY_R)){
                snake_free(&gamestate);
                map_free(gamestate.height, gamestate.map);
                initialize_game(&gamestate, hud_height, height, width);
            }else if((CheckCollisionPointRec(GetMousePosition(), gamestate.exit_button) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
                IsKeyPressed(KEY_Q)){
                gamestate.should_exit = true;
            }
        }

        BeginDrawing();
            game_drawing(&gamestate);
        EndDrawing();
    }
    snake_free(&gamestate);
    map_free(gamestate.height, gamestate.map); //還記憶體
    CloseWindow(); //關閉 Raylib 視窗
    return 0;
}

//畫矩形並將文字至中
void draw_button(Rectangle r, const char* label, Color fill){
    DrawRectangleRec(r, fill);
    DrawRectangleLinesEx(r, 2, WHITE);
    int font_size = (int)(r.height * 0.55f);
    DrawText(label, 
             (int)(r.x + (r.width - (MeasureText(label, font_size)))/2.0f),
             (int)(r.y + (r.height - font_size)/2.0f),
             font_size, WHITE);
}

bool map_size_setting(int* out_height, int* out_width){
    InitWindow(640, 420, "Snake Game - Map Size");
    SetTargetFPS(60);

    float font = 30.0f; //標題文字大小
    float button_size = font * 1.8f; // -/+按鈕邊長
    float gap = font * 0.5f; // -/+按鈕 和 數值 的間距
    float value_width = font * 2.8f; // 夾在-/+按鈕之間的數值顯示區寬度
    float margin_x = font * 3.0f; //左右邊界留白

    //數值控制區([-][數值][+])每個部件的 x 座標
    float group_width = button_size * 2.0f + gap * 2.0f + value_width;
    float minus_x = 640 - margin_x - group_width;
    float value_x = minus_x + button_size + gap;
    float plus_x = value_x + value_width + gap;

    //垂直排列
    float title_y = font * 1.4f;
    float height_row_y = title_y + font * 2.6f;
    float width_row_y = height_row_y + button_size + font * 0.9f;
    float confirm_width = 640 / 3.0f;
    float confirm_height = button_size + font * 0.3f;
    float confirm_x = (640 - confirm_width) / 2.0f;
    float confirm_y = width_row_y + button_size + font * 1.3f;

    SizeSelectUI ui = {
        .height = 15,
        .width = 15,
        .confirmed = false,
        .height_minus = (Rectangle){minus_x, height_row_y, button_size, button_size},
        .height_plus  = (Rectangle){plus_x,  height_row_y, button_size, button_size},
        .width_minus  = (Rectangle){minus_x, width_row_y,  button_size, button_size},
        .width_plus   = (Rectangle){plus_x,  width_row_y,  button_size, button_size},
        .confirm_button = (Rectangle){confirm_x, confirm_y, confirm_width, confirm_height}
    };

    while(WindowShouldClose() == false && ui.confirmed == false){
        //調整高度(5~35)
        if((CheckCollisionPointRec(GetMousePosition(), ui.height_minus) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
            IsKeyPressed(KEY_DOWN)){
            if(ui.height > 5) --ui.height;
        }
        if((CheckCollisionPointRec(GetMousePosition(), ui.height_plus) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
            IsKeyPressed(KEY_UP)){
            if(ui.height < 35) ++ui.height;
        }
        //調整寬度(5~45)
        if((CheckCollisionPointRec(GetMousePosition(), ui.width_minus) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
            IsKeyPressed(KEY_LEFT)){
            if(ui.width > 5) --ui.width;
        }
        if((CheckCollisionPointRec(GetMousePosition(), ui.width_plus) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
            IsKeyPressed(KEY_RIGHT)){
            if(ui.width < 45) ++ui.width;
        }

        if((CheckCollisionPointRec(GetMousePosition(), ui.confirm_button) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
            IsKeyPressed(KEY_ENTER)){
            ui.confirmed = true;
        }

        BeginDrawing();
            ClearBackground((Color){32, 48, 38, 255});
            const char* title = "Select Map Size (Min: 5)";
            DrawText(title, (640 - MeasureText(title, (int)font))/2, (int)title_y, (int)font, RAYWHITE);

            int label_font = (int)(font * 0.93f);
            // Height 列
            int label_height_y = (int)(height_row_y + (button_size - label_font)/2.0f);
            int height_value_y = (int)(height_row_y + (button_size - font)/2.0f);
            const char* height_value = TextFormat("%d", ui.height);
            DrawText("Height:", (int)margin_x, label_height_y, label_font, LIGHTGRAY);
            DrawText(height_value, (int)(value_x + (value_width - MeasureText(height_value, (int)font))/2.0f), height_value_y, (int)font, YELLOW);
            draw_button(ui.height_minus, "-", DARKGRAY);
            draw_button(ui.height_plus,  "+", DARKGRAY);
            // Width 列
            int label_width_y = (int)(width_row_y + (button_size - label_font)/2.0f);
            int width_value_y = (int)(width_row_y + (button_size - font)/2.0f);
            const char* width_value = TextFormat("%d", ui.width);
            DrawText("Width:", (int)margin_x, label_width_y, label_font, LIGHTGRAY);
            DrawText(width_value, (int)(value_x + (value_width - MeasureText(width_value, (int)font))/2.0f), width_value_y, (int)font, YELLOW);
            draw_button(ui.width_minus, "-", DARKGRAY);
            draw_button(ui.width_plus,  "+", DARKGRAY);

            //確認按鈕
            draw_button(ui.confirm_button, "Confirm", (Color){20, 110, 55, 255});
        EndDrawing();
    }
    CloseWindow();
    if(ui.confirmed == true){
        *out_height = ui.height;
        *out_width = ui.width;
    }
    return ui.confirmed;
}

char** map_create(int height, int width){
    char** map = (char**)malloc(height * sizeof(char*)); //配置 height 列的指標空間
    for(int y = 0; y < height; ++y){
        map[y] = (char*)malloc(width*sizeof(char)); //為每一列配置 width 格的字元空間
        for(int x = 0; x < width; ++x){
            map[y][x] = ' '; //將每一格設為空白
        }
    }
    return map;
}

void map_free(int height, char** map){
    for(int y = 0; y < height; ++y){
        free(map[y]);
    }
    free(map);
}

bool snake_malloc(GameState* gamestate, int capacity){
    gamestate->snakeX = (int*)malloc(capacity * sizeof(int));
    gamestate->snakeY = (int*)malloc(capacity * sizeof(int));
    
    if(gamestate->snakeX == NULL || gamestate->snakeY == NULL){
        snake_free(gamestate);
        return false;
    }else{
        gamestate->snake_capacity = capacity;
        return true;
    }
}

void snake_free(GameState* gamestate){
    free(gamestate->snakeX);
    free(gamestate->snakeY);
    gamestate->snakeX = NULL;
    gamestate->snakeY = NULL;
    gamestate->snake_capacity = 0;
    gamestate->snake_length = 0;
}

bool snake_capacity_check(GameState* gamestate, int needed){
    if(needed <= gamestate->snake_capacity) return true;
    else{
        int new_capacity = gamestate->snake_capacity * 2;
        while(needed > new_capacity) new_capacity *= 2;

        int* newX = (int*)realloc(gamestate->snakeX, new_capacity*sizeof(int));
        if(newX == NULL) return false;
        gamestate->snakeX = newX;
        int* newY = (int*)realloc(gamestate->snakeY, new_capacity*sizeof(int));
        if(newY == NULL) return false;
        gamestate->snakeY = newY;
        
        gamestate->snake_capacity = new_capacity;
        return true;
    }
}

int hud_height_calculation(int height, int width){
    int hud = (int)(height * CELL_SIZE * 0.12f);
    if(hud < 30) hud = 30;
    else if(hud > 70) hud = 70;

    if(width < 7 && height > 10) hud = 36;
    return hud;
}

void level_setting(GameState* gamestate){
    const double base_intervals[3] = {0.30, 0.24, 0.19};
    const int booster_probabilities[3] = {45, 35, 25};

    gamestate->base_moveInterval = base_intervals[gamestate->level - 1];
    gamestate->booster_probability = booster_probabilities[gamestate->level -1];
    gamestate->level_notice_timer = 1.5; //顯示切關提示 1.5 秒

    //等到加/減速完再更新新的移動間隔時間
    if(gamestate->slow_timer <= 0.0 && gamestate->speed_timer <= 0.0){
        gamestate->moveInterval = gamestate->base_moveInterval;
    }

    if(gamestate->level == 1) return;

    int total_cell = gamestate->height * gamestate->width;
    int walkable_cell = 0;
    for(int y = 0; y < gamestate->height; ++y){
        for(int x = 0; x < gamestate->width; ++x){
            if(gamestate->map[y][x] != '#') ++walkable_cell;
        }
    }
    //計算該關的目標分數
    int target_food_increment = (int)(walkable_cell * (0.06f + 0.02f*(gamestate->level)));
    if(target_food_increment < 3) target_food_increment = 3;
    else if(target_food_increment > 15) target_food_increment = 15;
    int score_increment = target_food_increment * gamestate->food_point;
    gamestate->target_score += score_increment;

    //清除上一關殘留的道具
    for(int y = 0; y < gamestate->height; ++y){
        for(int x = 0; x < gamestate->width; ++x){
            if(gamestate->map[y][x] == 'B') gamestate->map[y][x] = ' ';
        }
    }

    //計算要追加多少障礙物
    int extra_obstacle = (total_cell / 50) + (gamestate->level - 1);
    if(extra_obstacle < 1) extra_obstacle = 1;
    else if(extra_obstacle > 8) extra_obstacle = 8;

    //至少保留 35% 的可走空間
    int min_walkable = (int)(total_cell * 0.35f);
    int added = 0; //已經成功多放了幾個 '#'
    int attempt = 0; //嘗試次數

    while(added < extra_obstacle && walkable_cell > min_walkable && attempt < total_cell*3){
        ++attempt;
        int obstacle_X, obstacle_Y;
        if(find_empty_cell(gamestate, &obstacle_X, &obstacle_Y, false, false) == false) break;
        int distance = abs(obstacle_X - gamestate->snakeX[0]) + abs(obstacle_Y - gamestate->snakeY[0]);
        if(gamestate->map[obstacle_Y][obstacle_X] == ' ' && distance >= 3){
            gamestate->map[obstacle_Y][obstacle_X] = '#';
            --walkable_cell;
            ++added;
        }
    }

    //確保現有食物不會被新障礙物封死
    for(int y = 0; y < gamestate->height; ++y){
        for(int x = 0; x < gamestate->width; ++x){
            if(gamestate->map[y][x] == 'F') ensure_food_access(gamestate, x, y);
        }
    }

    gamestate->history_count = 0; //避免退回到新障礙物上
}

void initialize_game(GameState* gamestate, int hud_height, int height, int width){
    gamestate->hud_height = hud_height;
    gamestate->height = height;
    gamestate->width = width;
    gamestate->is_game_start = false;
    gamestate->is_paused = false;
    gamestate->is_game_over = false;
    gamestate->is_game_win = false;
    gamestate->should_exit = false;
    gamestate->x_movement = 1;//預設往右走
    gamestate->y_movement = 0;
    gamestate->moveTimer = 0.0;
    gamestate->speed_timer = 0.0;
    gamestate->slow_timer = 0.0;
    gamestate->base_moveInterval = 0.3; //蛇每 0.3 秒走一格
    gamestate->moveInterval = gamestate->base_moveInterval;
    gamestate->lives = 3;
    gamestate->last_booster = Booster_None;
    gamestate->history_count = 0;

    //建地圖
    gamestate->map = map_create(height, width);
    if(gamestate->map == NULL){
        gamestate->is_game_over = true;
        return;
    }
    //配置蛇座標的初始容量
    if(snake_malloc(gamestate, height * width) == false){
        map_free(height, gamestate->map);
        gamestate->map = NULL;
        gamestate->is_game_over = true;
        return;
    }

    //將蛇的長度預設為 3，並且出現在畫面中央
    gamestate->snake_length = 3;
    for(int i = 0; i < gamestate->snake_length; ++i){
        gamestate->snakeX[i] = (width / 2) - i; //蛇的身體一節一節向左排
        gamestate->snakeY[i] = height / 2;
    }

    //隨機生成障礙物
    int obstacle_count = height * width / 20;
    if(obstacle_count < 3) obstacle_count = 3;
    int obstacle_X, obstacle_Y;
    for(int i = 0; i < obstacle_count; ++i){
        if(find_empty_cell(gamestate, &obstacle_X, &obstacle_Y, false, true) == false)
            break;
        gamestate->map[obstacle_Y][obstacle_X] = '#';
    }

    //隨機生成食物
    generate_food(gamestate);

    //設定分數
    int total_cells = height * width;
    int walkable_cells = total_cells - obstacle_count;

    int target_food = walkable_cells * 0.12f;
    if(target_food < 5) target_food = 5;
    else if(target_food > 40) target_food = 40; 

    gamestate->current_score = 0;
    gamestate->food_point = 10;
    gamestate->target_score = target_food * gamestate->food_point;

    gamestate->level = 1;
    gamestate->max_level = 3;
    gamestate->booster_probability = 45;
    gamestate->level_notice_timer = 0.0;
    level_setting(gamestate);

    //設定 Start/Restart/Exit 按鈕的尺寸與位置
    int screen_width = width * CELL_SIZE;
    int screen_height = height * CELL_SIZE;
    int button_font_size;
    float button_Y[3];
    float button_height[3];
    float button_width[3];
    const char* label[3] = {"Start", "Restart", "Exit"};

    for(int i = 0; i < 3; ++i){
        int padding = (int)(screen_width * 0.1f);
        if(padding < 12) padding = 12;
        else if(padding > 60) padding = 60;
        int max_button_width = screen_width - padding*2;
        if(max_button_width < 40) max_button_width = 40;

        if(i == 0){
            button_font_size = (int)(screen_width * 0.09f);
            if(button_font_size < 20) button_font_size = 20;
            else if(button_font_size < 25) button_font_size = 25;
            else if(button_font_size > 60) button_font_size = 60;

            int max_button_height = (int)(screen_height * 0.45f);
            if(max_button_height < 24) max_button_height = 24;
            while(button_font_size > 12 && (
                  MeasureText(label[i], button_font_size) + button_font_size*1.2f > max_button_width||
                  button_font_size * 1.6f > max_button_height))
                --button_font_size;
            
            button_Y[i] = hud_height + (screen_height / 2.0f - (button_font_size * 1.6f) / 2.0f);
        }else{
            button_font_size = (int)(screen_width * 0.06f);
            if(button_font_size < 15) button_font_size = 15;
            else if(button_font_size < 20) button_font_size = 20;
            else if(button_font_size > 44) button_font_size = 44;

            int max_button_height = (int)(screen_height * 0.28f);
            if(max_button_height < 22) max_button_height = 22;
            while(button_font_size > 10 && (
                  MeasureText("Restart", button_font_size) + button_font_size*1.2f > max_button_width*0.48f||
                  button_font_size * 1.6f > max_button_height))
                --button_font_size;

            button_Y[i] = hud_height + screen_height/2 + gamestate->height*0.9f; 
        }
        button_height[i] = button_font_size * 1.6f;
        button_width[i] = MeasureText(label[i], button_font_size) + button_font_size * 1.2f;
    }
        //Start 置中
        float start_X = (screen_width - button_width[0]) / 2.0f;
        gamestate->start_button = (Rectangle){start_X, button_Y[0], button_width[0], button_height[0]};
        
        //Restart, Exit
        float gap = screen_width * 0.04f;
        if(gap < 6.0f) gap = 6.0f;
        else if(gap > 24.0f) gap = 24.0f;

        float max_pair_width = screen_width - 8.0f * 2;
        float pair_width = button_width[1] + gap + button_width[2];
        if(pair_width > max_pair_width){
            gap = max_pair_width - (button_width[1] + button_width[2]);
        }
        if(gap < 0.0f){
            //並排放不下 -> 改 Exit 放在 Restart 下方
            float vertical_gap = button_height[1] * 0.25f;
            if(vertical_gap < 4.0f) vertical_gap = 4.0f;
            else if(vertical_gap > 12.0f) vertical_gap = 12.0f;

            float restart_X = (screen_width - button_width[1]) / 2.0f;
            float exit_X = (screen_width - button_width[2]) / 2.0f;
            float exit_Y = button_Y[1] + button_height[1] + vertical_gap;

            gamestate->restart_button =  (Rectangle){restart_X, button_Y[1], button_width[1], button_height[1]};
            gamestate->exit_button =  (Rectangle){exit_X, exit_Y, button_width[2], button_height[2]};
        }else{
            //並排置中
            float pair_X = (screen_width - pair_width) / 2.0f;
            gamestate->restart_button =  (Rectangle){pair_X, button_Y[1], button_width[1], button_height[1]};
            gamestate->exit_button =  (Rectangle){pair_X+button_width[1]+gap, button_Y[2], button_width[2], button_height[2]};
        }
}

bool is_on_snake(GameState* gamestate, int x, int y){
    for(int i = 0; i < gamestate->snake_length; ++i){
        if(gamestate->snakeX[i] == x && gamestate->snakeY[i] == y)
            return true;
    }
    return false;
}

int count_open_neighbor(GameState* gamestate, int x, int y){
    int dx[4] = {1, -1, 0, 0};
    int dy[4] = {0, 0, 1, -1};
    int open_neighbor_count = 0;

    for(int i = 0; i < 4; ++i){
        int nextX = x + dx[i];
        int nextY = y + dy[i];
        if(nextX >= 0 && nextX < gamestate->width &&
           nextY >= 0 && nextY < gamestate->height &&
           gamestate->map[nextY][nextX] != '#'){
            ++open_neighbor_count;
        }
    }
    return open_neighbor_count;
}

bool find_empty_cell(GameState* gamestate,
                     int* out_x, int* out_y,
                     bool last_resort, bool avoid_safe_zone){
    
    int max_tries = gamestate->height * gamestate->width * 2;

    for(int attempt = 0; attempt < max_tries; ++attempt){
        int x = rand() % gamestate->width;
        int y = rand() % gamestate->height;

        if(gamestate->map[y][x] == ' ' && is_on_snake(gamestate, x, y) == false){
            if(!(avoid_safe_zone && (y == gamestate->height / 2 &&
                                     gamestate->width / 2 - 2 <= x && x <= gamestate->width / 2 + 3))){
                if(count_open_neighbor(gamestate, x, y) >= 2){
                    *out_x = x;
                    *out_y = y;
                    return true;
                }
            }
        }
    }

    if(last_resort == true){
        for(int y = 0; y < gamestate->height; ++y){
            for(int x = 0; x < gamestate->width; ++x){
                if(gamestate->map[y][x] == ' ' && is_on_snake(gamestate, x, y) == false){
                    *out_x = x;
                    *out_y = y;
                    return true;
                }
            }
        }
    }
    return false;
}

void ensure_food_access(GameState* gamestate, int x, int y){
    int dx[4] = {1, -1, 0, 0};
    int dy[4] = {0, 0, 1, -1};
    int open_neighbor_count = 0;
    int obstacle_X[4];
    int obstacle_Y[4];
    int obstacle_count = 0;

    for(int i = 0; i < 4; ++i){
        int nextX = x + dx[i];
        int nextY = y + dy[i];
        if(nextX >= 0 && nextX < gamestate->width &&
            nextY >= 0 && nextY < gamestate->height){
            if(gamestate->map[nextY][nextX] == '#'){
                obstacle_X[obstacle_count] = nextX;
                obstacle_Y[obstacle_count] = nextY;
                ++obstacle_count;
            }else{
                ++open_neighbor_count;
            }
        }
    }

    for(int i = 0; i < obstacle_count && open_neighbor_count < 2; ++i){
        gamestate->map[obstacle_Y[i]][obstacle_X[i]] = ' ';
        ++open_neighbor_count;
    }
}

void generate_food(GameState* gamestate){
    int food_X, food_Y;
    if(find_empty_cell(gamestate, &food_X, &food_Y, true, false) == true){
        gamestate->map[food_Y][food_X] = 'F';
        ensure_food_access(gamestate, food_X, food_Y);
    }
}

void generate_booster(GameState* gamestate){
    //每次生成前先清除原本的道具
    for(int y = 0; y <gamestate->height; ++y){
        for(int x = 0; x < gamestate->width; ++x){
            if(gamestate->map[y][x] == 'B')
                gamestate->map[y][x] = ' ';
        }
    }

    //道具生成
    int booster_X, booster_Y;
    if(find_empty_cell(gamestate, &booster_X, &booster_Y, false, false) == true){
        gamestate->map[booster_Y][booster_X] = 'B';
        ensure_food_access(gamestate, booster_X, booster_Y);
    }
}

void snakestate(GameState* gamestate, double frameInterval){
    if(gamestate->slow_timer > 0.0){
        gamestate->slow_timer -= frameInterval;
        if(gamestate->slow_timer <= 0.0){
            gamestate->slow_timer = 0.0;
            gamestate->moveInterval = gamestate->base_moveInterval;
        }
    }else if(gamestate->speed_timer > 0.0){
        gamestate->speed_timer -= frameInterval;
        if(gamestate->speed_timer <= 0.0){
            gamestate->speed_timer = 0.0;
            gamestate->moveInterval = gamestate->base_moveInterval;
        }
    }
    gamestate->moveTimer += frameInterval; //累加距離上一幀經過的時間
    if(gamestate->moveTimer < gamestate->moveInterval) return; //若未達到設定的間隔門檻，就先不移動
    else gamestate->moveTimer = 0.0;

    //計算蛇頭下一步會到達的位置
    int nextX = gamestate->snakeX[0] + gamestate->x_movement;
    int nextY = gamestate->snakeY[0] + gamestate->y_movement;

    //檢查是否撞牆
    if(nextX < 0 || nextX >= gamestate->width || nextY < 0 || nextY >= gamestate->height){
        collision_and_life(gamestate, nextX, nextY);
        return;
    }

    //檢查是否撞到障礙物
    if(gamestate->map[nextY][nextX] == '#'){
        collision_and_life(gamestate, nextX, nextY);
        return;
    }

    int tailX = gamestate->snakeX[gamestate->snake_length - 1];
    int tailY = gamestate->snakeY[gamestate->snake_length - 1];
    int oldHeadX = gamestate->snakeX[0];
    int oldHeadY = gamestate->snakeY[0];

    if(gamestate->history_count < 64){
        gamestate->historyX[gamestate->history_count] = oldHeadX;
        gamestate->historyY[gamestate->history_count] = oldHeadY;
        ++gamestate->history_count;
    }else{
        for(int i = 1; i < 64; ++i){
            gamestate->historyX[i - 1] = gamestate->historyX[i];
            gamestate->historyY[i - 1] = gamestate->historyY[i];
        }
        gamestate->historyX[63] = oldHeadX;
        gamestate->historyY[63] = oldHeadY;
    }

    //每節身體跟著前一節走
    for(int i = gamestate->snake_length - 1; i > 0; --i){
        gamestate->snakeX[i] = gamestate->snakeX[i-1];
        gamestate->snakeY[i] = gamestate->snakeY[i-1];
    }
    //更新蛇頭的新位置
    gamestate->snakeX[0] = nextX;
    gamestate->snakeY[0] = nextY;

    //檢查是否撞到自己身體
    for(int i = 1; i < gamestate->snake_length; ++i){
        if(gamestate->snakeX[0] == gamestate->snakeX[i] && gamestate->snakeY[0] == gamestate->snakeY[i]){
            collision_and_life(gamestate, nextX, nextY);
            return;
        }
    }

    //吃到食物身體變長->加分 + 生成新食物
    if(gamestate->map[nextY][nextX] == 'F'){
        if(snake_capacity_check(gamestate, gamestate->snake_length + 1) == true){
            gamestate->snakeX[gamestate->snake_length] = tailX;
            gamestate->snakeY[gamestate->snake_length] = tailY;
            ++gamestate->snake_length;

            gamestate->current_score += gamestate->food_point;
            if(gamestate->current_score >= gamestate->target_score){
                if(gamestate->level < gamestate->max_level){
                    ++gamestate->level;
                    level_setting(gamestate);
                }else{
                    gamestate->is_game_win = true;
                    return;
                }
            }

            gamestate->map[nextY][nextX] = ' ';
            generate_food(gamestate);

            // 45% 機率生成一顆道具
            if(rand() % 100 < gamestate->booster_probability){
                generate_booster(gamestate);
            }
        }else{
            gamestate->is_game_over = true;
            return;
        }
    }

    //吃到道具
    if(gamestate->map[nextY][nextX] == 'B'){
        gamestate->map[nextY][nextX] = ' ';
        int roll = rand() % 3;

        if(roll == 0){
            gamestate->last_booster = Booster_Speed;
            gamestate->speed_timer = 3.0;
            gamestate->moveInterval = gamestate->base_moveInterval * 0.6;
        }else if(roll == 1){
            gamestate->last_booster = Booster_Size_Reducer;
            gamestate->snake_length -= 2;
            if(gamestate->snake_length < 3) gamestate->snake_length = 3;
        }else{
            gamestate->last_booster = Booster_Extra_Life;
            if(gamestate->lives < 3) ++gamestate->lives;
        }
    }
}

void redirect(GameState* gamestate){
    int headX = gamestate->snakeX[0];
    int headY = gamestate->snakeY[0];
    int dx = gamestate->x_movement;
    int dy = gamestate->y_movement;

    int candidate_dx[4];
    int candidate_dy[4];

    if(dx != 0){
        //原本水平移動->轉向上/下(先挑往地圖中央靠的那一側)
        int first_dy = (headY >= gamestate->height/2) ? -1 : 1;
        candidate_dx[0] = 0;   candidate_dy[0] = first_dy;  //靠中央的 90 度
        candidate_dx[1] = 0;   candidate_dy[1] = -first_dy; //另一 90 度
        candidate_dx[2] = dx;  candidate_dy[2] = 0;         //原方向
        candidate_dx[3] = -dx; candidate_dy[3] = 0;         //180 度掉頭
    }else{
        //原本垂直移動->轉向左/右(先挑往地圖中央靠的那一側)
        int first_dx = (headX >= gamestate->width/2) ? -1 : 1;
        candidate_dx[0] = first_dx;  candidate_dy[0] = 0;   //靠中央的 90 度
        candidate_dx[1] = -first_dx; candidate_dy[1] = 0;   //另一 90 度
        candidate_dx[2] = 0;         candidate_dy[2] = dy;  //原方向
        candidate_dx[3] = 0;         candidate_dy[3] = -dy; //180 度掉頭
    }

    //看哪個候選方向可行
    for(int i = 0; i < 4; ++i){
        int nextX = headX + candidate_dx[i];
        int nextY = headY + candidate_dy[i];
        
        if(nextX >= 0 && nextX < gamestate->width &&
           nextY >= 0 && nextY < gamestate->height &&
           gamestate->map[nextY][nextX] != '#' &&
           is_on_snake(gamestate, nextX, nextY) == false){
            gamestate->x_movement = candidate_dx[i];
            gamestate->y_movement = candidate_dy[i];
            return;
        }
    }

    //四個方向都不行->退回前 3 格
    rewind_snake(gamestate, 3);
}

void rewind_snake(GameState* gamestate, int backsteps){
    int actual_backsteps = backsteps;
    if(backsteps > gamestate->history_count)
        actual_backsteps = gamestate->history_count;

    int head = gamestate->history_count - actual_backsteps; //退回後，蛇頭在歷史陣列中的位置

    //先把能對齊歷史軌跡的節數填好
    int placed = 0;
    for(int i = 0; i < gamestate->snake_length; ++i){
        int history_index = head - i; //蛇每節身體在歷史陣列中的位置
        if(history_index < 0) break;
        gamestate->snakeX[i] = gamestate->historyX[history_index];
        gamestate->snakeY[i] = gamestate->historyY[history_index];
        ++placed;
    }

    //剩餘的往目前移動的反方向接回去
    for(int i = placed; i <gamestate->snake_length; ++i){
        int prevX = gamestate->snakeX[i - 1];
        int prevY = gamestate->snakeY[i - 1];
        int candidateX = prevX - gamestate->x_movement;
        int candidateY = prevY - gamestate->y_movement;

        if(candidateX >= 0 && candidateX < gamestate->width &&
           candidateY >= 0 && candidateY < gamestate->height){
            gamestate->snakeX[i] = candidateX;
            gamestate->snakeY[i] = candidateY;
        }else{
            gamestate->snakeX[i] = prevX;
            gamestate->snakeY[i] = prevY;
        }
    }
    gamestate->history_count = head;
}

void collision_and_life(GameState* gamestate, int nextX, int nextY){
    if(gamestate->lives > 0){
        --gamestate->lives;
        if(gamestate->lives == 0){
            gamestate->slow_timer = 0.0;
            gamestate->speed_timer = 0.0;
            gamestate->is_game_over = true;
            return;
        }

        if(nextX < 0 || nextX >= gamestate->width ||
           nextY < 0 || nextY >= gamestate->height){
            if(nextX < 0) gamestate->snakeX[0] = 0;
            else if(nextX >= gamestate->width) gamestate->snakeX[0] = gamestate->width - 1;
            if(nextY < 0) gamestate->snakeY[0] = 0;
            else if(nextY >= gamestate->height) gamestate->snakeY[0] = gamestate->height - 1;
            redirect(gamestate);
        }else if(gamestate->map[nextY][nextX] == '#'){
            gamestate->map[nextY][nextX] = ' ';
            rewind_snake(gamestate, 3);
        }else{
            rewind_snake(gamestate, 3);
            redirect(gamestate);
        }
        
        //扣命後->長度縮短 1 、給予 2 秒減速
        if(gamestate->snake_length > 3) --gamestate->snake_length;
        gamestate->speed_timer = 0.0;
        gamestate->slow_timer = 2.0;
        gamestate->moveInterval = gamestate->base_moveInterval * 1.6;
        gamestate->moveTimer = 0.0;
        return;
    }
}

//用 WSAD 鍵控制上下左右，並防止 180 度轉向
void navigation_control(GameState* gamestate){
    if(IsKeyPressed(KEY_W) && gamestate->y_movement != 1){gamestate->x_movement = 0; gamestate->y_movement = -1;}
    if(IsKeyPressed(KEY_S) && gamestate->y_movement != -1){gamestate->x_movement = 0; gamestate->y_movement = 1;}
    if(IsKeyPressed(KEY_A) && gamestate->x_movement != 1){gamestate->x_movement = -1; gamestate->y_movement = 0;}
    if(IsKeyPressed(KEY_D) && gamestate->x_movement != -1){gamestate->x_movement = 1; gamestate->y_movement = 0;}
}

void game_drawing(GameState* gamestate){
    int screen_width = gamestate->width * CELL_SIZE;
    int screen_height = gamestate->height * CELL_SIZE;
    // 畫上方 hud 資訊列
    hud_drawing(gamestate, screen_width);
    //畫遊戲螢幕底色(淺綠色)
    DrawRectangle(0, gamestate->hud_height, screen_width, screen_height, (Color){144, 200, 144, 255});

    //畫出蛇的身體(頭是橘色，身體是黃色)
    for(int i = 0; i < gamestate->snake_length; ++i){
        Color c = (i == 0) ? ORANGE : YELLOW;
        DrawRectangle(gamestate->snakeX[i]*CELL_SIZE,
                      gamestate->hud_height + gamestate->snakeY[i]*CELL_SIZE,
                      CELL_SIZE, CELL_SIZE, c);
    }

    //畫出障礙物、食物、道具
    for(int y = 0; y < gamestate->height; ++y){
        for(int x = 0; x < gamestate->width; ++x){
            int posX = x * CELL_SIZE;
            int posY = gamestate->hud_height + y * CELL_SIZE;
            if(gamestate->map[y][x] == '#')
                DrawRectangle(posX, posY, CELL_SIZE, CELL_SIZE, BLACK);
            else if(gamestate->map[y][x] == 'F')
                DrawCircle(posX+CELL_SIZE/2, posY+CELL_SIZE/2, CELL_SIZE*0.45, (Color){255, 55, 50, 255});
            else if(gamestate->map[y][x] == 'B')
                DrawCircle(posX+CELL_SIZE/2, posY+CELL_SIZE/2, CELL_SIZE*0.45, BLUE);
        }
    }

    //畫出切關提示
    if(gamestate->is_game_start == true && gamestate->is_game_over == false && gamestate->is_game_win == false &&
       gamestate->level_notice_timer > 0.0){
        const char* level_text = TextFormat("LEVEL %d", gamestate->level);
        int notice_font_size = (int)(screen_width * 0.12f);
        if(notice_font_size < 20) notice_font_size = 20;
        else if(notice_font_size > 60) notice_font_size = 60;

        int padding = (int)(screen_width * 0.1f);
        if(padding < 12) padding = 12;
        else if(padding > 60) padding = 60;
        int max_text_width = screen_width - padding*2;
        if(max_text_width < 20) max_text_width = 20;
        while(notice_font_size > 15 && MeasureText(level_text, notice_font_size) > max_text_width)
            --notice_font_size;

        int text_width = MeasureText(level_text, notice_font_size);
        int notice_width = text_width + padding;
        if(notice_width > screen_width - 8) notice_width = screen_width - 8;
        else if(notice_width < 24) notice_width = 24;

        int notice_height = (int)(notice_font_size * 1.75f);
        int max_notice_height = screen_height / 2;
        if(notice_height > max_notice_height) notice_height = max_notice_height;
        else if(notice_height < 28) notice_height = 28;

        int notice_X = (screen_width - notice_width) / 2;
        int notice_Y = gamestate->hud_height + (screen_height - notice_height)/2;

        //透明度淡出
        double ratio = gamestate->level_notice_timer / 1.5;
        unsigned char transparency = (unsigned char)(80 + 110 * ratio);
        DrawRectangle(notice_X, notice_Y, notice_width, notice_height, (Color){0, 0, 0, transparency});
        DrawRectangleLines(notice_X, notice_Y, notice_width, notice_height, YELLOW);
        DrawText(level_text,
                 notice_X + (notice_width - text_width)/2, 
                 notice_Y + (notice_height - notice_font_size)/2,
                 notice_font_size, WHITE);
    }

    //畫出暫停遮罩
    if(gamestate->is_game_start == true && gamestate->is_game_over == false &&
       gamestate->is_game_win == false && gamestate->is_paused == true){
        DrawRectangle(0, gamestate->hud_height, screen_width, screen_height, (Color){0, 0, 0, 140});

        const char* pause_title = "PAUSED";
        const char* pause_sub1 = "Press P to resume";
        const char* pause_sub2 = "(-10 points per pause).";

        int min_side = (screen_width > screen_height) ? screen_height : screen_width;
        int padding = (int)(screen_width * 0.03f);
        if(padding < 6) padding = 6;
        else if(padding > 16) padding = 16;

        int title_font_size = (int)(min_side * 0.12f);
        if(title_font_size < 18) title_font_size = 18;
        while(title_font_size > 12 && MeasureText(pause_title, title_font_size) > screen_width - padding*2)
            --title_font_size;

        int sub_font_size = (int)(title_font_size * 0.45f);
        if(sub_font_size < 12) sub_font_size = 12;
        while((sub_font_size > 8) && ( 
              (MeasureText(pause_sub1, sub_font_size) > screen_width - padding*2) ||
               MeasureText(pause_sub2, sub_font_size) > screen_width - padding*2))
            --sub_font_size;

        int gap_title = (int)(min_side * 0.03f);
        if(gap_title < 6) gap_title = 6;
        else if(gap_title > 20) gap_title = 20;

        int gap_sub = (int)(sub_font_size * 0.35f);
        if(gap_sub < 3) gap_sub = 3;
        else if(gap_sub > 10) gap_sub = 10;

        int total_block_height = title_font_size + gap_title + sub_font_size*2 +gap_sub;

        int title_X = (screen_width - MeasureText(pause_title, title_font_size)) / 2;
        int title_Y = gamestate->hud_height + (screen_height - total_block_height)/2;
        int bold = (title_font_size >= 40) ? 2 : 1;
        DrawText(pause_title, title_X,        title_Y,        title_font_size, YELLOW);
        DrawText(pause_title, title_X + bold, title_Y,        title_font_size, YELLOW);
        DrawText(pause_title, title_X,        title_Y + bold, title_font_size, YELLOW);
        DrawText(pause_title, title_X + bold, title_Y + bold, title_font_size, YELLOW);

        int sub1_x = (screen_width - MeasureText(pause_sub1, sub_font_size))/2;
        int sub1_y = title_Y + title_font_size + gap_title;
        DrawText(pause_sub1, sub1_x, sub1_y, sub_font_size, RAYWHITE);
        int sub2_x = (screen_width - MeasureText(pause_sub2, sub_font_size))/2;
        int sub2_y = sub1_y + sub_font_size + gap_sub;
        DrawText(pause_sub2, sub2_x, sub2_y, sub_font_size, RAYWHITE);
    }

    if(gamestate->is_game_start == false || gamestate->is_game_over == true || gamestate->is_game_win == true){
        Rectangle buttons[2];
        const char* labels[2];
        Color fills[2];
        Color text_colors[2];
        int button_font_size;
        int draw_count = 0;

        int padding = (int)(screen_width * 0.1f);
        if(padding < 12) padding = 12;
        else if(padding > 60) padding = 60;
        int max_text_width = screen_width - padding*2;
        if(max_text_width < 40) max_text_width = 40;

        if(gamestate->is_game_start == false){
            //Start 按鈕設定
            button_font_size = (int)(screen_width * 0.09f);
            if(button_font_size < 20) button_font_size = 20;
            else if(button_font_size < 25) button_font_size = 25;
            else if(button_font_size > 60) button_font_size = 60;

            int max_button_height = (int)(screen_height * 0.45f);
            if(max_button_height < 24) max_button_height = 24;
            while(button_font_size > 12 && (
                  MeasureText("Start", button_font_size) + button_font_size*1.2f > max_text_width||
                  button_font_size * 1.6f > max_button_height))
                --button_font_size;

            buttons[0] = gamestate->start_button;
            labels[0] = "Start";
            fills[0] = (Color){20 , 65, 30, 255};
            text_colors[0] = WHITE;
            draw_count = 1;
            
        }else{
            //畫出 "Game Over!" 或 "You Win!"
            const char *title = (gamestate->is_game_win == true) ? "You Win!" : "Game Over!";
            Color title_color = (gamestate->is_game_win == true) ? (Color){255, 191, 0, 255} : RED;

            int title_font_size = (int)(screen_width * 0.13f);
            if(title_font_size < 23) title_font_size = 23;
            else if(title_font_size < 28) title_font_size = 28;
            else if(title_font_size > 80) title_font_size = 80;

            int max_title_height = (int)(screen_height * 0.42f);
            if(max_title_height < 26) max_title_height = 26;
            while(title_font_size > 12 && (
                  MeasureText(title, title_font_size) > max_text_width ||
                  title_font_size > max_title_height))
                --title_font_size;
            
            while(title_font_size > 15 && MeasureText(title, title_font_size) > screen_width-padding*2)
                -- title_font_size;

            int title_width = MeasureText(title, title_font_size);
            int title_X = (screen_width - title_width) / 2;
            int title_Y = gamestate->hud_height + (screen_height / 2) - title_font_size - gamestate->height * 0.1f;
            int bold = (title_font_size >= 40) ? 2 : 1;
            DrawText(title, title_X,        title_Y,        title_font_size, title_color);
            DrawText(title, title_X + bold, title_Y,        title_font_size, title_color);
            DrawText(title, title_X,        title_Y + bold, title_font_size, title_color);
            DrawText(title, title_X + bold, title_Y + bold, title_font_size, title_color);

            //Restart/Exit 按鈕設定
            button_font_size = (int)(screen_width * 0.06f);
            if(button_font_size < 15) button_font_size = 15;
            else if(button_font_size < 20) button_font_size = 20;
            else if(button_font_size > 44) button_font_size = 44;

            int max_button_height = (int)(screen_height * 0.28f);
            if(max_button_height < 22) max_button_height = 22;
            while(button_font_size > 10 && (
                  MeasureText("Restart", button_font_size) + button_font_size*1.2f > max_text_width*0.48f ||
                  button_font_size * 1.6f > max_button_height))
                --button_font_size;

            buttons[0] = gamestate->restart_button;
            labels[0] = "Restart";
            fills[0] = (Color){250, 155, 45, 255};
            text_colors[0] = WHITE;

            buttons[1] = gamestate->exit_button;
            labels[1] = "Exit";
            fills[1] = DARKGRAY;
            text_colors[1] = RAYWHITE;

            draw_count = 2;
        }
        //畫出按鈕、其中文字
        for(int i = 0; i < draw_count; ++i){
            Rectangle button = buttons[i];
            const char* label = labels[i];
            Color fill = fills[i];
            DrawRectangleRec(button, fill);
            DrawRectangleLinesEx(button, 2, WHITE);

            int button_text_width = MeasureText(label, button_font_size);
            int button_text_X = (int) button.x + (button.width - button_text_width) / 2;
            int button_text_Y = (int) button.y + (button.height - button_font_size) / 2;
            DrawText(label, button_text_X, button_text_Y, button_font_size, text_colors[i]);
        }
    }
}

void hud_drawing(GameState* gamestate, int screen_width){
    DrawRectangle(0, 0, screen_width, gamestate->hud_height, GRAY);
    DrawLine(0, gamestate->hud_height-1, screen_width, gamestate->hud_height-1, WHITE);

    char hud_text[64];
    char sample_text[64];
    const char* label = NULL;
    double timer = 0.0;

    if(gamestate->slow_timer > 0.0){
        label = (screen_width < 360) ? "SLW" : "Slow";
        timer = gamestate->slow_timer;
    }else if(gamestate->speed_timer > 0.0){
        label = (screen_width < 360) ? "SPD" : "Speed";
        timer = gamestate->speed_timer;
    }

    if(screen_width < 360){
        if(label != NULL){
            snprintf(hud_text, sizeof(hud_text), "LV%d SCR:%d/%d HP:%d  %s:%.0f",
                     gamestate->level, gamestate->current_score, gamestate->target_score, gamestate->lives, label, timer);
        }else{
            snprintf(hud_text, sizeof(hud_text), "LV%d SCR:%d/%d HP:%d",
                     gamestate->level, gamestate->current_score, gamestate->target_score, gamestate->lives);
        }
        snprintf(sample_text, sizeof(sample_text), "LV%d SCR:%d/%d HP:%d SPD:0",
                 gamestate->max_level, gamestate->target_score, gamestate->target_score, gamestate->lives);
    }else{
        if(label != NULL){
            snprintf(hud_text, sizeof(hud_text), "LV: %d/%d  Score: %04d/%04d  HP: %d  %s: %.1fs",
                 gamestate->level, gamestate->max_level, gamestate->current_score, gamestate->target_score, gamestate->lives, label, timer);
        }else{
            snprintf(hud_text, sizeof(hud_text), "LV: %d/%d  Score: %04d/%04d  HP: %d",
                 gamestate->level, gamestate->max_level, gamestate->current_score, gamestate->target_score, gamestate->lives);
        }
        snprintf(sample_text, sizeof(sample_text), "LV: %d/%d  Score: %04d/%04d  HP: %d  Speed: 0.0s",
                 gamestate->max_level, gamestate->max_level, gamestate->target_score, gamestate->target_score, gamestate->lives);
    }

    int padding = (int)(screen_width * 0.03f);
    if(padding < 6) padding = 6;
    else if(padding > 16) padding = 16;
    int max_text_width = screen_width - padding * 2;

    int min_side = (screen_width < gamestate->hud_height) ? screen_width : gamestate->hud_height;
    int hud_font_size = (int)(min_side * 0.45f);
    int max_height = gamestate->hud_height - 6;
    if(hud_font_size > max_height) hud_font_size = max_height;
    if(hud_font_size < 14) hud_font_size = 14;

    while(hud_font_size > 1 && MeasureText(sample_text, hud_font_size) > max_text_width)
        --hud_font_size;

    DrawText(hud_text, padding, (gamestate->hud_height - hud_font_size) / 2, hud_font_size, WHITE);
}