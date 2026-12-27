#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <stdbool.h>

#define CELL_SIZE 30

//將所有遊戲狀態組合在 GameState 這個結構中
typedef struct{
    char** map;
    int hud_height; //資訊列高度
    int height; //遊戲螢幕高
    int width; //遊戲螢幕寬
    int x_movement; //水平移動方向(-1:左，0:不動，1:右)
    int y_movement; //垂直移動方向(-1:上，0:不動，1:下)
    int* snakeX; //記錄蛇每一節身體的 X 座標(0 是頭)
    int* snakeY; //記錄蛇每一節身體的 Y 座標(0 是頭)
    int snake_capacity; //目前已配置的容量上限
    int snake_length; //蛇目前的長度
    int current_score;
    int target_score;
    int food_point;
    double moveTimer; //自從蛇上次走了一步之後過了多久
    double moveInterval; //蛇走一步要等多久
    bool is_game_over;
    bool is_game_win;
    Rectangle restart_button;
} GameState;

char** map_create(int height, int width);
void map_free(int height, char** map);
bool snake_malloc(GameState* gamestate, int capacity);
void snake_free(GameState* gamestate);
bool snake_capacity_check(GameState* gamestate, int needed);
int hud_height_calculation(int height, int width);
void initialize_game(GameState* gamestate, int hud_height, int height, int width);
void snakestate(GameState* gamestate, double frameInterval);
void navigation_control(GameState* gamestate);
void game_drawing(GameState* gamestate);
void generate_food(GameState* gamestate);
void hud_drawing(GameState* gamestate, int screen_width);

int main(void) {
    srand(time(0));

    //詢問玩家地圖的長與寬，小於5重問
    int height = 0, width = 0;
    while(height < 5 || width < 5){
        printf("Enter map height and width(min 5): \n");
        scanf("%d%d", &height, &width);
    }

    //開啟 Raylib 視窗
    int hud_height = hud_height_calculation(height, width);
    InitWindow(width * CELL_SIZE, height * CELL_SIZE + hud_height, "Snake Game");
    SetTargetFPS(60); //每秒更新 60 幀

    //初始化遊戲狀態
    GameState gamestate = {0};
    initialize_game(&gamestate, hud_height, height, width);

    while (!WindowShouldClose()) {
        double frameInterval = GetFrameTime(); //距離上一幀過了幾秒
        if(gamestate.is_game_over == false && gamestate.is_game_win == false){
            navigation_control(&gamestate);
            snakestate(&gamestate, frameInterval);
        }else{
            if((CheckCollisionPointRec(GetMousePosition(), gamestate.restart_button) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) ||
                IsKeyPressed(KEY_R)){
                snake_free(&gamestate);
                map_free(gamestate.height, gamestate.map);
                initialize_game(&gamestate, hud_height, height, width);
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

void initialize_game(GameState* gamestate, int hud_height, int height, int width){
    gamestate->hud_height = hud_height;
    gamestate->height = height;
    gamestate->width = width;
    gamestate->is_game_over = false;
    gamestate->is_game_win = false;
    gamestate-> x_movement = 1;//預設往右走
    gamestate-> y_movement = 0;
    gamestate->moveTimer = 0.0;
    gamestate->moveInterval = 0.3; //蛇每 0.3 秒走一格

    //建地圖
    gamestate->map = map_create(height, width);
    if(gamestate->map == NULL){
        gamestate->is_game_over = true;
        return;
    }
    //配置蛇座標的初始容量
    if(snake_malloc(gamestate, height * width) == false){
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
        do{
            obstacle_X = rand() % width;
            obstacle_Y = rand() % height;
        //障礙物生成在非空白處、蛇的身體上或蛇頭的前方 3 格內 -> 重選
        } while((gamestate->map[obstacle_Y][obstacle_X] != ' ') || 
                (obstacle_Y == height / 2 && width / 2 - 2 <= obstacle_X && obstacle_X <= width / 2 + 3));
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

    //設定 Restart 按鈕的尺寸與位置
    int screen_width = width * CELL_SIZE;
    int screen_height = height * CELL_SIZE;

    int button_font_size = (int)(screen_width * 0.06f);
    if(button_font_size < 15) button_font_size = 15;
    else if(button_font_size < 20) button_font_size = 20;

    float button_width = MeasureText("Restart", button_font_size) + button_font_size * 1.2f;
    float button_height = button_font_size * 1.6f;
    float button_X = (screen_width - button_width) / 2.0f;
    float button_Y = hud_height + (screen_height / 2.0f) + gamestate->height * 0.9f;

    gamestate->restart_button = (Rectangle){button_X, button_Y, button_width, button_height};
}

void generate_food(GameState* gamestate){
    int food_X, food_Y;
    bool on_snake;
    do{
        food_X = rand() % gamestate->width;
        food_Y = rand() % gamestate->height;

        on_snake = false;
        for(int i = 0; i < gamestate->snake_length; ++i){
            if(gamestate->snakeX[i] == food_X && gamestate->snakeY[i] == food_Y){
                on_snake = true;
                break;
            }
        }
    //食物生成在非空白處或蛇的身體上 -> 重選
    } while((gamestate->map[food_Y][food_X] != ' ') ||
            (on_snake == true));
    gamestate->map[food_Y][food_X] = 'F';
}

void snakestate(GameState* gamestate, double frameInterval){
    gamestate->moveTimer += frameInterval; //累加距離上一幀經過的時間
    if(gamestate->moveTimer < gamestate->moveInterval) return; //若未達到設定的間隔門檻，就先不移動
    gamestate->moveTimer = 0;

    //計算蛇頭下一步會到達的位置
    int nextX = gamestate->snakeX[0] + gamestate->x_movement;
    int nextY = gamestate->snakeY[0] + gamestate->y_movement;

    //檢查是否撞牆
    if(nextX < 0 || nextX >= gamestate->width || nextY < 0 || nextY >= gamestate->height){
        gamestate->is_game_over = true;
        return;
    }

    //檢查是否撞到障礙物
    if(gamestate->map[nextY][nextX] == '#'){
        gamestate->is_game_over = true;
        return;
    }

    int tailX = gamestate->snakeX[gamestate->snake_length - 1];
    int tailY = gamestate->snakeY[gamestate->snake_length - 1];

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
            gamestate->is_game_over = true;
            return;
        }
    }

    //吃到食物身體變長->加分 + 生成新食物
    if(gamestate->map[nextY][nextX] == 'F'){
        if(snake_capacity_check(gamestate, gamestate->snake_length + 1) == true){
            gamestate->snakeX[gamestate->snake_length] = tailX;
            gamestate->snakeY[gamestate->snake_length] = tailY;
            ++gamestate->snake_length;

            //加分、檢查是否達到目標分數
            gamestate->current_score += gamestate->food_point;
            if(gamestate->current_score >= gamestate->target_score){
                gamestate->is_game_win = true;
                return;
            }

            gamestate->map[nextY][nextX] = ' ';
            generate_food(gamestate);
        }else{
            gamestate->is_game_over = true;
            return;
        }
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

    //畫出障礙物、食物
    for(int y = 0; y < gamestate->height; ++y){
        for(int x = 0; x < gamestate->width; ++x){
            if(gamestate->map[y][x] == '#')
                DrawRectangle(x*CELL_SIZE, gamestate->hud_height + y*CELL_SIZE, CELL_SIZE, CELL_SIZE, BLACK);
            else if(gamestate->map[y][x] == 'F')
                DrawRectangle(x*CELL_SIZE, gamestate->hud_height + y*CELL_SIZE, CELL_SIZE, CELL_SIZE, RED);
        }
    }

    if(gamestate->is_game_over == true || gamestate->is_game_win == true){
        //畫出 "Game Over!" 或 "You Win!"
        int title_font_size = (int)(screen_width * 0.13f);
        if(title_font_size < 23) title_font_size = 23;
        else if(title_font_size < 28) title_font_size = 28;

        const char *title = (gamestate->is_game_win == true) ? "You Win!" : "Game Over!";
        Color title_color = (gamestate->is_game_win == true) ? GOLD : RED;

        int title_width = MeasureText(title, title_font_size);
        int title_X = (screen_width - title_width) / 2;
        int title_Y = gamestate->hud_height + (screen_height / 2) - title_font_size - gamestate->height * 0.1f;
        int bold = (title_font_size >= 40) ? 2 : 1;
        DrawText(title, title_X,        title_Y,        title_font_size, title_color);
        DrawText(title, title_X + bold, title_Y,        title_font_size, title_color);
        DrawText(title, title_X,        title_Y + bold, title_font_size, title_color);
        DrawText(title, title_X + bold, title_Y + bold, title_font_size, title_color);

        //畫出 Restart 按鈕
        DrawRectangleRec(gamestate->restart_button, DARKGRAY);
        DrawRectangleLinesEx(gamestate->restart_button, 2, WHITE);

        int button_font_size = (int)(screen_width * 0.06f);
        if(button_font_size < 15) button_font_size = 15;
        else if(button_font_size < 20) button_font_size = 20;
        int button_text_width = MeasureText("Restart", button_font_size);
        int button_text_X = (int) gamestate->restart_button.x + (gamestate->restart_button.width - button_text_width) / 2;
        int button_text_Y = (int) gamestate->restart_button.y + (gamestate->restart_button.height - button_font_size) / 2;
        DrawText("Restart", button_text_X, button_text_Y, button_font_size, WHITE);
    }
}

void hud_drawing(GameState* gamestate, int screen_width){
    DrawRectangle(0, 0, screen_width, gamestate->hud_height, GRAY);
    DrawLine(0, gamestate->hud_height-1, screen_width, gamestate->hud_height-1, WHITE);

    char hud_text[64];
    int hud_font_size = (int)(gamestate->hud_height * 0.45f);
    if(hud_font_size < 14) hud_font_size = 14;
    snprintf(hud_text, sizeof(hud_text), "Score: %04d/%04d", gamestate->current_score, gamestate->target_score);
    DrawText(hud_text, 10, (gamestate->hud_height - hud_font_size) / 2, hud_font_size, WHITE);
}