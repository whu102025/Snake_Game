#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#define CELL_SIZE 30

char** map_create(int height, int width);
void map_free(int height, char** map);

int main(void) {
    //詢問玩家地圖的長與寬，小於5重問
    int height = 0, width = 0;
    while(height < 5 || width < 5){
        printf("Enter map heigth and width(min 5): \n");
        scanf("%d%d", &height, &width);
    }

    //建地圖
    char** map = map_create(height, width);

    //開啟視窗
    InitWindow(width * CELL_SIZE, height * CELL_SIZE, "Snake Game");
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        BeginDrawing();
            ClearBackground(RAYWHITE);
            //畫背景底色
            for(int y = 0; y < height; ++y){
                for(int x = 0; x < width; ++x){
                    DrawRectangle(x * CELL_SIZE, y * CELL_SIZE, CELL_SIZE, CELL_SIZE, (Color){144, 200, 144, 255});
                }
            }
        EndDrawing();
    }
    map_free(height, map); //還記憶體
    CloseWindow();
    return 0;
}

char** map_create(int height, int width){
    char** map = (char**)malloc(height * sizeof(char*));
    for(int y = 0; y < height; ++y){
        map[y] = (char*)malloc(width*sizeof(char));
        for(int x = 0; x < width; ++x){
            map[y][x] = ' ';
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