#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <stdbool.h>

#define CELL_SIZE 30

//將所有遊戲狀態組合在 GameState 這個結構中
typedef struct{
    int height;
    int width;
    char** map;
    int x_movement; //水平移動方向(-1:左，0:不動，1:右)
    int y_movement; //垂直移動方向(-1:上，0:不動，1:下)
    int snakeX[1000]; //記錄蛇每一節身體的 X 座標(0 是頭)
    int snakeY[1000]; //記錄蛇每一節身體的 Y 座標(0 是頭)
    int snake_length; //蛇目前的長度
    double moveTimer; //自從蛇上次走了一步之後過了多久
    double moveInterval; //蛇走一步要等多久
    bool is_game_over;
} GameState;

char** map_create(int height, int width);
void map_free(int height, char** map);
void initialize_game(GameState* gamestate, int height, int width);
void snakestate(GameState* gamestate, double frameInterval);
void navigation_control(GameState* gamestate);
void game_drawing(GameState* gamestate);
void generate_food(GameState* gamestate);

int main(void) {
    srand(time(0));

    //詢問玩家地圖的長與寬，小於5重問
    int height = 0, width = 0;
    while(height < 5 || width < 5){
        printf("Enter map height and width(min 5): \n");
        scanf("%d%d", &height, &width);
    }

    //初始化遊戲狀態
    GameState gamestate;
    initialize_game(&gamestate, height, width);

    //開啟 Raylib 視窗
    InitWindow(width * CELL_SIZE, height * CELL_SIZE, "Snake Game");
    SetTargetFPS(60); //每秒更新 60 幀

    while (!WindowShouldClose()) {
        double frameInterval = GetFrameTime(); //距離上一幀過了幾秒
        if(gamestate.is_game_over == false){
            navigation_control(&gamestate);
            snakestate(&gamestate, frameInterval);
        }

        BeginDrawing();
            game_drawing(&gamestate);
        EndDrawing();
    }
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

void initialize_game(GameState* gamestate, int height, int width){
    gamestate->height = height;
    gamestate->width = width;
    gamestate->is_game_over = false;

    //建地圖
    gamestate->map = map_create(height, width);

    //將蛇的長度預設為 3，並且出現在畫面中央
    gamestate->snake_length = 3;
    for(int i = 0; i < gamestate->snake_length; ++i){
        gamestate->snakeX[i] = (width / 2) - i; //蛇的身體一節一節向左排
        gamestate->snakeY[i] = height / 2;
    }

    gamestate-> x_movement = 1;//預設往右走
    gamestate-> y_movement = 0;
    gamestate->moveTimer = 0.0;
    gamestate->moveInterval = 0.3; //蛇每 0.3 秒走一格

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

}

void generate_food(GameState* gamestate){
    int food_X, food_Y;
    do{
        food_X = rand() % gamestate->width;
        food_Y = rand() % gamestate->height;
    //食物生成在非空白處、蛇的身體上或蛇頭的前方 3 格內 -> 重選
    } while((gamestate->map[food_Y][food_X] != ' ') ||
            (food_Y == gamestate->height / 2 && gamestate->width / 2 - 2 <= food_X && food_X <= gamestate->width / 2 + 3));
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

    //檢查是否撞到自己身體
    for(int i = 1; i < gamestate->snake_length-1; ++i){
        if(nextX == gamestate->snakeX[i] && nextY == gamestate->snakeY[i]){
            gamestate->is_game_over = true;
            return;
        }
    }

    //每節身體跟著前一節走
    for(int i = gamestate->snake_length - 1; i > 0; --i){
        gamestate->snakeX[i] = gamestate->snakeX[i-1];
        gamestate->snakeY[i] = gamestate->snakeY[i-1];
    }

    //吃到食物身體變長 + 生成新食物
    if(gamestate->map[nextY][nextX] == 'F'){
        gamestate->snakeX[gamestate->snake_length] = gamestate->snakeX[gamestate->snake_length-1];
        gamestate->snakeY[gamestate->snake_length] = gamestate->snakeY[gamestate->snake_length-1];
        ++gamestate->snake_length;

        gamestate->map[nextY][nextX] = ' ';
        generate_food(gamestate);
    }

    //更新蛇頭的新位置
    gamestate->snakeX[0] = nextX;
    gamestate->snakeY[0] = nextY;
}

//用 WSAD 鍵控制上下左右，並防止 180 度轉向
void navigation_control(GameState* gamestate){
    if(IsKeyPressed(KEY_W) && gamestate->y_movement != 1){gamestate->x_movement = 0; gamestate->y_movement = -1;}
    if(IsKeyPressed(KEY_S) && gamestate->y_movement != -1){gamestate->x_movement = 0; gamestate->y_movement = 1;}
    if(IsKeyPressed(KEY_A) && gamestate->x_movement != 1){gamestate->x_movement = -1; gamestate->y_movement = 0;}
    if(IsKeyPressed(KEY_D) && gamestate->x_movement != -1){gamestate->x_movement = 1; gamestate->y_movement = 0;}
}

void game_drawing(GameState* gamestate){
    ClearBackground((Color){144, 200, 144, 255}); //畫背景底色(淺綠色)

    //畫出蛇的身體(頭是橘色，身體是黃色)
    for(int i = 0; i < gamestate->snake_length; ++i){
        Color c = (i == 0) ? ORANGE : YELLOW;
        DrawRectangle(gamestate->snakeX[i]*CELL_SIZE, gamestate->snakeY[i]*CELL_SIZE, CELL_SIZE, CELL_SIZE, c);
    }

    //畫出障礙物、食物
    for(int y = 0; y < gamestate->height; ++y){
        for(int x = 0; x < gamestate->width; ++x){
            if(gamestate->map[y][x] == '#')
                DrawRectangle(x*CELL_SIZE, y*CELL_SIZE, CELL_SIZE, CELL_SIZE, BLACK);
            else if(gamestate->map[y][x] == 'F')
                DrawRectangle(x*CELL_SIZE, y*CELL_SIZE, CELL_SIZE, CELL_SIZE, RED);
        }
    }

    //畫出 Gameover
    if(gamestate->is_game_over == true){
        int font_size = (int)(gamestate->width * CELL_SIZE * 0.1f);
        if(font_size < 27) font_size = 27;
        int text_width = MeasureText("Game Over!", font_size);
        int bold = (font_size >= 40) ? 2 : 1;
        DrawText("Game Over!", (gamestate->width * CELL_SIZE - text_width) / 2, (gamestate->height * CELL_SIZE - font_size) / 2, font_size, RED);
        DrawText("Game Over!", (gamestate->width * CELL_SIZE - text_width) / 2 + bold, (gamestate->height * CELL_SIZE - font_size) / 2, font_size, RED);
        DrawText("Game Over!", (gamestate->width * CELL_SIZE - text_width) / 2, (gamestate->height * CELL_SIZE - font_size) / 2 + bold, font_size, RED);
        DrawText("Game Over!", (gamestate->width * CELL_SIZE - text_width) / 2 + bold, (gamestate->height * CELL_SIZE - font_size) / 2 + bold, font_size, RED);
    }
}