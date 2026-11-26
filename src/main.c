#include "raylib.h"

int main(void)
{
    const int screenWidth = 960;
    const int screenHeight = 540;
    const float playerSize = 40.0f;
    const float playerSpeed = 280.0f;

    Vector2 player = {
        (screenWidth - playerSize) / 2.0f,
        (screenHeight - playerSize) / 2.0f
    };

    InitWindow(screenWidth, screenHeight, "raylib 2D game");
    SetTargetFPS(60);

    while (!WindowShouldClose())
    {
        const float deltaTime = GetFrameTime();
        Vector2 movement = { 0.0f, 0.0f };

        if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) movement.x += 1.0f;
        if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) movement.x -= 1.0f;
        if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S)) movement.y += 1.0f;
        if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W)) movement.y -= 1.0f;

        if (movement.x != 0.0f && movement.y != 0.0f)
        {
            movement.x *= 0.70710678f;
            movement.y *= 0.70710678f;
        }

        player.x += movement.x * playerSpeed * deltaTime;
        player.y += movement.y * playerSpeed * deltaTime;

        if (player.x < 0.0f) player.x = 0.0f;
        if (player.y < 0.0f) player.y = 0.0f;
        if (player.x > screenWidth - playerSize) player.x = screenWidth - playerSize;
        if (player.y > screenHeight - playerSize) player.y = screenHeight - playerSize;

        BeginDrawing();
        ClearBackground((Color){ 24, 28, 38, 255 });

        DrawText("raylib 2D game starter", 24, 22, 28, RAYWHITE);
        DrawText("Move with WASD or the arrow keys. Press Esc to quit.",
                 24, 60, 18, LIGHTGRAY);
        DrawRectangleV(player, (Vector2){ playerSize, playerSize }, SKYBLUE);

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
