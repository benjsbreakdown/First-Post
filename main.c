#include "raylib.h"
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

#define MAX_LINES 500
#define MAX_CHARS 512
#define MAX_SHAPES 1000

// Shape types
typedef enum {
    SHAPE_CIRCLE,
    SHAPE_RECT,
    SHAPE_TEXT,
    SHAPE_MOVE,
    SHAPE_ROTATE,
    SHAPE_SCALE
} ShapeType;

typedef struct {
    ShapeType type;
    float x, y, w, h, radius;
    int r, g, b, a;
    char text[128];
    float rotation;
    float scale;
    float animTime;
    float animDuration;
} Shape;

char lines[MAX_LINES][MAX_CHARS];
int lineCount = 1;
int cursorX = 0;
int cursorY = 0;
int scrollY = 0;

Shape shapes[MAX_SHAPES];
int shapeCount = 0;

bool showEditor = true;
bool isAnimating = false;
float animationTime = 0.0f;

bool cmdDown(void) {
    return IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER) ||
           IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
}

bool isCommand(const char *w) {
    return strcmp(w, "Draw") == 0 || strcmp(w, "Move") == 0 ||
           strcmp(w, "Rotate") == 0 || strcmp(w, "Scale") == 0 ||
           strcmp(w, "Circle") == 0 || strcmp(w, "Rect") == 0 ||
           strcmp(w, "Text") == 0 || strcmp(w, "Color") == 0;
}

void insertChar(char c) {
    int len = strlen(lines[cursorY]);
    if (len < MAX_CHARS - 1) {
        for (int i = len; i >= cursorX; i--) lines[cursorY][i + 1] = lines[cursorY][i];
        lines[cursorY][cursorX] = c;
        cursorX++;
    }
}

void backspace(void) {
    if (cursorX > 0) {
        int len = strlen(lines[cursorY]);
        for (int i = cursorX - 1; i < len; i++) lines[cursorY][i] = lines[cursorY][i + 1];
        cursorX--;
    } else if (cursorY > 0) {
        int oldLen = strlen(lines[cursorY - 1]);
        if (oldLen + strlen(lines[cursorY]) < MAX_CHARS - 1) {
            strcat(lines[cursorY - 1], lines[cursorY]);
            for (int i = cursorY; i < lineCount - 1; i++) strcpy(lines[i], lines[i + 1]);
            lineCount--;
            cursorY--;
            cursorX = oldLen;
        }
    }
}

void newLine(void) {
    if (lineCount >= MAX_LINES) return;

    for (int i = lineCount; i > cursorY + 1; i--) strcpy(lines[i], lines[i - 1]);

    strcpy(lines[cursorY + 1], lines[cursorY] + cursorX);
    lines[cursorY][cursorX] = '\0';

    cursorY++;
    cursorX = 0;
    lineCount++;
}

void pasteText(const char *txt) {
    for (int i = 0; txt[i]; i++) {
        if (txt[i] == '\n') newLine();
        else if (txt[i] != '\r') insertChar(txt[i]);
    }
}

void copyAll(void) {
    static char buffer[MAX_LINES * MAX_CHARS];
    buffer[0] = '\0';

    for (int i = 0; i < lineCount; i++) {
        strcat(buffer, lines[i]);
        if (i < lineCount - 1) strcat(buffer, "\n");
    }

    SetClipboardText(buffer);
}

void drawHighlightedText(Font font, const char *text, int x, int y, int fontSize) {
    int i = 0;
    int drawX = x;

    while (text[i]) {
        if (isalpha(text[i])) {
            char word[64] = {0};
            int start = i;
            int w = 0;

            while (isalpha(text[i]) && w < 63) word[w++] = text[i++];
            word[w] = '\0';

            Color color = isCommand(word) ? ORANGE : RAYWHITE;
            DrawTextEx(font, word, (Vector2){drawX, y}, fontSize, 1, color);
            drawX += MeasureTextEx(font, word, fontSize, 1).x;
        }
        else if (isdigit(text[i])) {
            char num[64] = {0};
            int n = 0;

            while ((isdigit(text[i]) || text[i] == '.') && n < 63) num[n++] = text[i++];
            num[n] = '\0';

            DrawTextEx(font, num, (Vector2){drawX, y}, fontSize, 1, GREEN);
            drawX += MeasureTextEx(font, num, fontSize, 1).x;
        }
        else if (text[i] == '#') {
            DrawTextEx(font, text + i, (Vector2){drawX, y}, fontSize, 1, GRAY);
            break;
        }
        else {
            char c[2] = {text[i], 0};
            DrawTextEx(font, c, (Vector2){drawX, y}, fontSize, 1, LIGHTGRAY);
            drawX += MeasureTextEx(font, c, fontSize, 1).x;
            i++;
        }
    }
}

// Parse and execute drawing commands
void parseAndRender(void) {
    shapeCount = 0;
    Color currentColor = WHITE;

    for (int lineIdx = 0; lineIdx < lineCount; lineIdx++) {
        char line[MAX_CHARS];
        strcpy(line, lines[lineIdx]);

        // Skip comments
        if (line[0] == '#' || strlen(line) == 0) continue;

        // Tokenize
        char *tokens[64];
        int tokenCount = 0;
        char *token = strtok(line, " ");

        while (token && tokenCount < 64) {
            tokens[tokenCount++] = token;
            token = strtok(NULL, " ");
        }

        if (tokenCount == 0) continue;

        // Execute commands
        if (strcmp(tokens[0], "Color") == 0 && tokenCount >= 4) {
            currentColor = (Color){
                atoi(tokens[1]), atoi(tokens[2]), atoi(tokens[3]),
                tokenCount > 4 ? atoi(tokens[4]) : 255
            };
        }
        else if (strcmp(tokens[0], "Circle") == 0 && tokenCount >= 4) {
            if (shapeCount < MAX_SHAPES) {
                shapes[shapeCount].type = SHAPE_CIRCLE;
                shapes[shapeCount].x = atof(tokens[1]);
                shapes[shapeCount].y = atof(tokens[2]);
                shapes[shapeCount].radius = atof(tokens[3]);
                shapes[shapeCount].r = currentColor.r;
                shapes[shapeCount].g = currentColor.g;
                shapes[shapeCount].b = currentColor.b;
                shapes[shapeCount].a = currentColor.a;
                shapes[shapeCount].animDuration = 1.0f;
                shapeCount++;
            }
        }
        else if (strcmp(tokens[0], "Rect") == 0 && tokenCount >= 5) {
            if (shapeCount < MAX_SHAPES) {
                shapes[shapeCount].type = SHAPE_RECT;
                shapes[shapeCount].x = atof(tokens[1]);
                shapes[shapeCount].y = atof(tokens[2]);
                shapes[shapeCount].w = atof(tokens[3]);
                shapes[shapeCount].h = atof(tokens[4]);
                shapes[shapeCount].r = currentColor.r;
                shapes[shapeCount].g = currentColor.g;
                shapes[shapeCount].b = currentColor.b;
                shapes[shapeCount].a = currentColor.a;
                shapes[shapeCount].animDuration = 1.0f;
                shapeCount++;
            }
        }
        else if (strcmp(tokens[0], "Text") == 0 && tokenCount >= 4) {
            if (shapeCount < MAX_SHAPES) {
                shapes[shapeCount].type = SHAPE_TEXT;
                shapes[shapeCount].x = atof(tokens[1]);
                shapes[shapeCount].y = atof(tokens[2]);
                strcpy(shapes[shapeCount].text, tokens[3]);
                shapes[shapeCount].r = currentColor.r;
                shapes[shapeCount].g = currentColor.g;
                shapes[shapeCount].b = currentColor.b;
                shapes[shapeCount].a = currentColor.a;
                shapeCount++;
            }
        }
    }
}

void drawShapes(void) {
    for (int i = 0; i < shapeCount; i++) {
        Shape *s = &shapes[i];
        Color c = (Color){s->r, s->g, s->b, s->a};

        float alpha = 1.0f;
        if (isAnimating && s->animTime < s->animDuration) {
            alpha = s->animTime / s->animDuration;
        }

        c.a = (unsigned char)(c.a * alpha);

        switch (s->type) {
            case SHAPE_CIRCLE:
                DrawCircle((int)s->x, (int)s->y, s->radius * alpha, c);
                break;
            case SHAPE_RECT:
                DrawRectangle((int)s->x, (int)s->y, (int)(s->w * alpha), (int)(s->h * alpha), c);
                break;
            case SHAPE_TEXT:
                DrawText(s->text, (int)s->x, (int)s->y, 20, c);
                break;
            default:
                break;
        }

        s->animTime += GetFrameTime();
    }
}

int main(void) {
    InitWindow(1200, 800, "Script Drawing Animator");
    SetTargetFPS(60);

    Font font = GetFontDefault();

    strcpy(lines[0], "# Animate Drawing Engine");
    strcpy(lines[1], "Color 255 100 50");
    strcpy(lines[2], "Circle 300 300 80");
    strcpy(lines[3], "Rect 550 350 100 100");
    strcpy(lines[4], "Color 100 200 255");
    strcpy(lines[5], "Circle 800 400 60");
    strcpy(lines[6], "Color 255 255 100");
    strcpy(lines[7], "Text 100 100 TEST");
    lineCount = 8;

    int fontSize = 22;
    int lineHeight = 30;
    int leftMargin = 70;
    int topMargin = 60;

    parseAndRender();

    while (!WindowShouldClose()) {
        // Editor input
        if (showEditor) {
            int ch = GetCharPressed();
            while (ch > 0) {
                if (ch >= 32 && ch <= 126) insertChar((char)ch);
                ch = GetCharPressed();
            }

            if (IsKeyPressed(KEY_ENTER)) newLine();
            if (IsKeyPressed(KEY_BACKSPACE)) backspace();

            if (IsKeyPressed(KEY_LEFT) && cursorX > 0) cursorX--;
            if (IsKeyPressed(KEY_RIGHT) && cursorX < (int)strlen(lines[cursorY])) cursorX++;

            if (IsKeyPressed(KEY_UP) && cursorY > 0) {
                cursorY--;
                if (cursorX > (int)strlen(lines[cursorY])) cursorX = strlen(lines[cursorY]);
            }

            if (IsKeyPressed(KEY_DOWN) && cursorY < lineCount - 1) {
                cursorY++;
                if (cursorX > (int)strlen(lines[cursorY])) cursorX = strlen(lines[cursorY]);
            }

            if (cmdDown() && IsKeyPressed(KEY_C)) copyAll();

            if (cmdDown() && IsKeyPressed(KEY_V)) {
                const char *clip = GetClipboardText();
                if (clip) pasteText(clip);
            }

            if (cmdDown() && IsKeyPressed(KEY_UP)) {
                cursorY = 0;
                cursorX = 0;
            }

            if (cmdDown() && IsKeyPressed(KEY_DOWN)) {
                cursorY = lineCount - 1;
                cursorX = strlen(lines[cursorY]);
            }

            scrollY = cursorY - 10;
            if (scrollY < 0) scrollY = 0;
        }

        // Animation controls
        if (IsKeyPressed(KEY_SPACE)) {
            isAnimating = !isAnimating;
            if (isAnimating) {
                animationTime = 0.0f;
                for (int i = 0; i < shapeCount; i++) {
                    shapes[i].animTime = 0.0f;
                }
            }
        }

        if (IsKeyPressed(KEY_R)) {
            parseAndRender();
            isAnimating = true;
            animationTime = 0.0f;
            for (int i = 0; i < shapeCount; i++) {
                shapes[i].animTime = 0.0f;
            }
        }

        if (IsKeyPressed(KEY_E)) {
            showEditor = !showEditor;
        }

        if (isAnimating) {
            animationTime += GetFrameTime();
        }

        BeginDrawing();
        ClearBackground((Color){25, 25, 32, 255});

        if (showEditor) {
            // Draw split screen - left editor, right preview
            int splitX = GetScreenWidth() / 2;

            // Editor section
            DrawRectangle(0, 0, splitX, GetScreenHeight(), (Color){20, 20, 25, 255});
            DrawRectangle(0, 0, splitX, 45, (Color){35, 35, 45, 255});
            DrawText("Script Editor", 20, 12, 22, RAYWHITE);
            DrawText("Space: Animate | R: Render | E: Toggle Editor", 20, 35, 14, LIGHTGRAY);

            for (int i = scrollY; i < lineCount && i < scrollY + 20; i++) {
                int y = topMargin + (i - scrollY) * lineHeight;
                if (y > GetScreenHeight() - 40) break;

                if (i == cursorY) {
                    DrawRectangle(0, y - 3, splitX, lineHeight, (Color){45, 45, 60, 255});
                }

                DrawText(TextFormat("%d", i + 1), 20, y, fontSize, DARKGRAY);
                drawHighlightedText(font, lines[i], leftMargin, y, fontSize);
            }

            int cursorScreenY = topMargin + (cursorY - scrollY) * lineHeight;
            int cursorScreenX = leftMargin + MeasureTextEx(font, TextSubtext(lines[cursorY], 0, cursorX), fontSize, 1).x;

            if ((GetTime() * 2.0) - (int)(GetTime() * 2.0) < 0.5) {
                DrawRectangle(cursorScreenX, cursorScreenY, 2, fontSize + 4, RAYWHITE);
            }

            // Preview section
            DrawRectangle(splitX, 0, splitX, GetScreenHeight(), (Color){25, 25, 32, 255});
            DrawRectangle(splitX, 0, splitX, 45, (Color){35, 35, 45, 255});
            DrawText("Preview", splitX + 20, 12, 22, RAYWHITE);
            DrawText(isAnimating ? "Animating..." : "Paused", splitX + 150, 12, 18, GREEN);

            // Draw shapes in preview area
            BeginScissorMode(splitX, 45, GetScreenWidth() - splitX, GetScreenHeight() - 45);
            drawShapes();
            EndScissorMode();

        } else {
            // Full screen animation view
            DrawRectangle(0, 0, GetScreenWidth(), 45, (Color){35, 35, 45, 255});
            DrawText("Full Animation View", 20, 12, 22, RAYWHITE);
            DrawText("Space: Play/Pause | R: Restart | E: Show Editor", 350, 12, 16, LIGHTGRAY);

            drawShapes();
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
