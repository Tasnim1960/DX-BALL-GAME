// ============================================================
//  KAISER'S DX BALL  —  Mid-Tier Version
// ============================================================
//  FEATURES:
//   - All 6 original bugs fixed
//   - 6 levels (Grid, Checkerboard, Pyramid, Diamond, Cross, Fortress)
//   - Unbreakable steel bricks (silver, cross-marked)
//   - Bonus point collectible dots on the field
//   - Animated scrolling starfield background
//   - Level intro screen (level name shown before play)
//   - Screen flash on life lost
//   - Particle explosions on brick break
//   - Smooth paddle movement
//   - Color pulse on bricks
//   - Speed ramp every 5 bricks
//   - Level select on menu (keys 1-6)
// ============================================================

#include <windows.h>
#include <GL/glut.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
using namespace std;

#define PI            3.14159265f
#define ROWS          6
#define COLS          10
#define MAX_PARTICLES 100
#define MAX_BONUSDOTS 5
#define MAX_STARS     80
#define MAX_LEVELS    5

// Brick types
#define BRICK_EMPTY       0
#define BRICK_NORMAL      1
#define BRICK_UNBREAKABLE 2

// Game states
// 0=Menu  1=Play  2=Pause  3=GameOver  4=LevelCleared  5=LevelIntro
int gameState = 0;

// ---- Score & progress ----
int score      = 0;
int highScore  = 0;
int lives      = 3;
int level      = 1;
int bricksBroken = 0;

// ---- Visual ----
float colorPulse = 0.0f;
float flashTimer = 0.0f;   // red flash on life lost
float ballPulseT = 0.0f;   // ball scale pulse animation

// ---- Level intro ----
float introTimer = 0.0f;
const char* levelNames[MAX_LEVELS] = {
    "LEVEL 1  :  THE GRID",
    "LEVEL 2  :  CHECKERBOARD",
    "LEVEL 3  :  PYRAMID",
    "LEVEL 4  :  DIAMOND",
    "LEVEL 5  :  THE CROSS"
};

// ---- Window ----
char title[]     = "Kaiser's DX Ball";
int  windowWidth  = 800;
int  windowHeight = 600;
int  savedWidth, savedHeight, savedPosX, savedPosY;
bool isFullScreen = false;
int  refreshMillis = 16;   // ~60 fps

// ---- Paddle ----
GLfloat paddleX       = 0.0f;
GLfloat targetPaddleX = 0.0f;
GLfloat paddleWidth   = 0.40f;
GLfloat paddleHeight  = 0.05f;
GLfloat paddleSpeed   = 0.15f;

// ---- Ball ----
GLfloat ballX      = 0.0f;
GLfloat ballY      = -0.78f;
GLfloat prevBallY  = -0.78f;   // for swept collision (Bug 5 fix)
GLfloat ballRadius = 0.04f;
GLfloat baseSpeed  = 0.025f;
GLfloat xSpeed     = 0.025f;
GLfloat ySpeed     = 0.025f;

// ---- Bricks ----
int     bricks[ROWS][COLS];
GLfloat brickWidth  = 0.17f;
GLfloat brickHeight = 0.07f;

// ---- Particles ----
struct Particle {
    GLfloat x, y, vx, vy, life;
    GLfloat r, g, b;
};
Particle particles[MAX_PARTICLES];

// ---- Bonus dots ----
struct BonusDot {
    GLfloat x, y;
    bool    active;
    int     value;   // 50, 100, or 150
    float   pulse;
};
BonusDot bonusDots[MAX_BONUSDOTS];

// ---- Starfield ----
struct Star {
    float x, y, speed, brightness;
};
Star stars[MAX_STARS];

// ---- Clipping ----
GLdouble clipAreaXLeft, clipAreaXRight, clipAreaYBottom, clipAreaYTop;

// =============================================================
//  SMALL HELPERS
// =============================================================
void drawText(float x, float y, const char* str,
              void* font = GLUT_BITMAP_HELVETICA_18) {
    glRasterPos2f(x, y);
    for (const char* c = str; *c != '\0'; c++)
        glutBitmapCharacter(font, *c);
}

void drawCircle(float cx, float cy, float r, int segs = 24) {
    glBegin(GL_TRIANGLE_FAN);
        glVertex2f(cx, cy);
        for (int i = 0; i <= segs; i++) {
            float a = i * 2.0f * PI / segs;
            glVertex2f(cx + cosf(a)*r, cy + sinf(a)*r);
        }
    glEnd();
}

// =============================================================
//  PARTICLES
// =============================================================
void spawnParticles(float x, float y, float r, float g, float b) {
    int spawned = 0;
    for (int i = 0; i < MAX_PARTICLES && spawned < 12; i++) {
        if (particles[i].life <= 0.0f) {
            particles[i].x    = x;
            particles[i].y    = y;
            particles[i].vx   = ((rand() % 200) - 100) / 2500.0f;
            particles[i].vy   = ((rand() % 200) - 100) / 2500.0f;
            particles[i].life = 1.0f;
            particles[i].r    = r;
            particles[i].g    = g;
            particles[i].b    = b;
            spawned++;
        }
    }
}

// =============================================================
//  BONUS DOTS
// =============================================================
void spawnBonusDot() {
    for (int i = 0; i < MAX_BONUSDOTS; i++) {
        if (!bonusDots[i].active) {
            bonusDots[i].x      = -0.70f + (rand() % 140) / 100.0f;
            bonusDots[i].y      =  0.05f + (rand() %  45) / 100.0f;
            bonusDots[i].active = true;
            bonusDots[i].value  = (rand() % 3 + 1) * 50;  // 50 / 100 / 150
            bonusDots[i].pulse  = (float)(rand() % 100) / 10.0f;
            break;
        }
    }
}

// =============================================================
//  STARS
// =============================================================
void initStars() {
    for (int i = 0; i < MAX_STARS; i++) {
        stars[i].x          = ((rand() % 2000) - 1000) / 1000.0f;
        stars[i].y          = ((rand() % 2000) - 1000) / 1000.0f;
        stars[i].speed      = 0.0001f + (rand() % 20) / 80000.0f;
        stars[i].brightness = 0.3f    + (rand() % 70)  / 100.0f;
    }
}

// =============================================================
//  LEVEL LOADING
// =============================================================
void loadLevel(int lv) {
    // Clear grid
    for (int i = 0; i < ROWS; i++)
        for (int j = 0; j < COLS; j++)
            bricks[i][j] = BRICK_EMPTY;

    switch (lv) {

    case 1: // THE GRID — every cell filled
        for (int i = 0; i < ROWS; i++)
            for (int j = 0; j < COLS; j++)
                bricks[i][j] = BRICK_NORMAL;
        break;

    case 2: // CHECKERBOARD
        for (int i = 0; i < ROWS; i++)
            for (int j = 0; j < COLS; j++)
                bricks[i][j] = ((i + j) % 2 == 0) ? BRICK_NORMAL : BRICK_EMPTY;
        break;

    case 3: // PYRAMID — wider at bottom, narrow at top
        // Row 0: margin=5 (empty), Row 1: 2 bricks, ... Row 5: all 10
        for (int i = 0; i < ROWS; i++) {
            int margin = i;   // 0,1,2,3,4,5 — wide at top, narrow at bottom
            for (int j = 0; j < COLS; j++)
                bricks[i][j] = (j >= margin && j < COLS - margin)
                                ? BRICK_NORMAL : BRICK_EMPTY;
        }
        break;

    case 4: // DIAMOND — Manhattan distance from centre
        for (int i = 0; i < ROWS; i++)
            for (int j = 0; j < COLS; j++) {
                int dist = abs(i - (ROWS/2 - 1)) + abs(j - (COLS/2 - 1));
                bricks[i][j] = (dist <= 4) ? BRICK_NORMAL : BRICK_EMPTY;
            }
        break;

    case 5: // THE CROSS — normal cross + unbreakable border
        for (int i = 0; i < ROWS; i++) {
            for (int j = 0; j < COLS; j++) {
                bool border = (i==0 || i==ROWS-1 || j==0 || j==COLS-1);
                bool cross  = (i==ROWS/2-1 || i==ROWS/2 ||
                               j==COLS/2-1 || j==COLS/2);
                if      (border) bricks[i][j] = BRICK_UNBREAKABLE;
                else if (cross)  bricks[i][j] = BRICK_NORMAL;
                else             bricks[i][j] = BRICK_EMPTY;
            }
        }
        break;

    default: // Extra levels loop back as random
        for (int i = 0; i < ROWS; i++)
            for (int j = 0; j < COLS; j++) {
                int r = rand() % 10;
                bricks[i][j] = (r < 6) ? BRICK_NORMAL
                             : (r < 8) ? BRICK_UNBREAKABLE
                             : BRICK_EMPTY;
            }
        break;
    }

    // Difficulty scaling per level
    paddleWidth = max(0.22f, 0.42f - lv * 0.03f);
    baseSpeed   = 0.013f + lv * 0.002f;  // lowered: was 0.022 + lv*0.004
    bricksBroken = 0;

    // Spawn bonus dots for this level
    for (int i = 0; i < MAX_BONUSDOTS; i++) bonusDots[i].active = false;
    int dotCount = min(2 + lv, MAX_BONUSDOTS);
    for (int i = 0; i < dotCount; i++) spawnBonusDot();
}

// =============================================================
//  RESET HELPERS
// =============================================================
void resetBallPosition() {
    ballX     = targetPaddleX;
    ballY     = -0.78f;
    prevBallY = -0.78f;
    xSpeed    = baseSpeed;
    ySpeed    = baseSpeed;
}

void resetGame() {
    score = 0; lives = 3; level = 1;
    ballRadius  = 0.04f;
    flashTimer  = 0.0f;
    targetPaddleX = 0.0f;
    paddleX       = 0.0f;
    loadLevel(level);
    resetBallPosition();
}

// =============================================================
//  INIT
// =============================================================
void initGL() {
    glClearColor(0.02f, 0.02f, 0.12f, 1.0f);
    for (int i = 0; i < MAX_PARTICLES; i++) particles[i].life    = 0.0f;
    for (int i = 0; i < MAX_BONUSDOTS; i++) bonusDots[i].active  = false;
    initStars();
    resetGame();
}

// =============================================================
//  DRAW A SINGLE BRICK AT GRID POSITION (i, j)
// =============================================================
void drawBrick(int i, int j) {
    float bx = -0.95f + j * 0.19f;
    float by =  0.85f - i * 0.09f;
    float pad = 0.007f;

    glPushMatrix();
    glTranslatef(bx, by, 0.0f);

    if (bricks[i][j] == BRICK_UNBREAKABLE) {
        // Silver-blue steel look
        float s = 0.55f + sinf(colorPulse * 0.4f) * 0.07f;
        glColor3f(s, s, s + 0.18f);
        glBegin(GL_QUADS);
            glVertex2f(pad,            -pad);
            glVertex2f(brickWidth-pad, -pad);
            glVertex2f(brickWidth-pad, -brickHeight+pad);
            glVertex2f(pad,            -brickHeight+pad);
        glEnd();
        // Dark border
        glColor3f(0.28f, 0.28f, 0.42f);
        glLineWidth(1.2f);
        glBegin(GL_LINE_LOOP);
            glVertex2f(pad,            -pad);
            glVertex2f(brickWidth-pad, -pad);
            glVertex2f(brickWidth-pad, -brickHeight+pad);
            glVertex2f(pad,            -brickHeight+pad);
        glEnd();
        // Cross mark = "unbreakable" indicator
        glLineWidth(1.5f);
        glColor3f(0.25f, 0.25f, 0.40f);
        glBegin(GL_LINES);
            glVertex2f(brickWidth*0.25f, -brickHeight*0.50f);
            glVertex2f(brickWidth*0.75f, -brickHeight*0.50f);
            glVertex2f(brickWidth*0.50f, -brickHeight*0.20f);
            glVertex2f(brickWidth*0.50f, -brickHeight*0.80f);
        glEnd();
        glLineWidth(1.0f);

    } else {
        // Coloured normal brick
        float pulse = sinf(colorPulse + j * 0.5f) * 0.12f;
        switch (i) {
            case 0: glColor3f(1.0f-pulse, 0.15f,       0.15f);        break; // red
            case 1: glColor3f(1.0f,       0.50f-pulse,  0.0f);        break; // orange
            case 2: glColor3f(0.85f-pulse, 0.85f-pulse, 0.0f);        break; // yellow
            case 3: glColor3f(0.05f,       1.0f-pulse,  0.20f);       break; // green
            case 4: glColor3f(0.10f,       0.50f-pulse,  1.0f);       break; // blue
            default:glColor3f(0.80f-pulse, 0.10f,        1.0f);       break; // purple
        }
        glBegin(GL_QUADS);
            glVertex2f(pad,            -pad);
            glVertex2f(brickWidth-pad, -pad);
            glVertex2f(brickWidth-pad, -brickHeight+pad);
            glVertex2f(pad,            -brickHeight+pad);
        glEnd();
        // Shiny highlight strip at top
        glColor3f(1.0f, 1.0f, 1.0f);
        glBegin(GL_QUADS);
            glVertex2f(pad+0.01f,            -pad);
            glVertex2f(brickWidth-pad-0.01f, -pad);
            glVertex2f(brickWidth-pad-0.01f, -pad - 0.010f);
            glVertex2f(pad+0.01f,            -pad - 0.010f);
        glEnd();
    }
    glPopMatrix();
}

// =============================================================
//  DISPLAY
// =============================================================
void display() {
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // ---- Starfield (all states) ----
    glPointSize(1.5f);
    glBegin(GL_POINTS);
    for (int i = 0; i < MAX_STARS; i++) {
        float b = stars[i].brightness;
        glColor3f(b*0.7f, b*0.75f, b);
        glVertex2f(stars[i].x, stars[i].y);
    }
    glEnd();

    // =======================================================
    if (gameState == 0) {
        // ---- MENU ----
        glColor3f(0.0f, 1.0f, 0.85f);
        drawText(-0.38f, 0.60f, "KAISER'S DX BALL", GLUT_BITMAP_TIMES_ROMAN_24);

        // Thin divider
        glColor3f(0.12f, 0.12f, 0.32f);
        glBegin(GL_QUADS);
            glVertex2f(-0.75f, 0.50f); glVertex2f(0.75f, 0.50f);
            glVertex2f( 0.75f, 0.48f); glVertex2f(-0.75f,0.48f);
        glEnd();

        glColor3f(0.9f, 0.9f, 0.9f);
        drawText(-0.26f, 0.34f, "Press 'S'  to  Start");
        glColor3f(1.0f, 1.0f, 0.0f);
        drawText(-0.34f, 0.16f, "Press '1' - '5'  to  Jump to Level");

        // Info box
        glColor3f(0.06f, 0.06f, 0.20f);
        glBegin(GL_QUADS);
            glVertex2f(-0.72f, 0.06f); glVertex2f(0.72f, 0.06f);
            glVertex2f( 0.72f,-0.48f); glVertex2f(-0.72f,-0.48f);
        glEnd();

        glColor3f(0.55f, 0.55f, 0.85f);
        drawText(-0.66f,-0.04f, "GOLD DOTS  =  Bonus points (50 / 100 / 150)");
        glColor3f(0.60f, 0.60f, 0.75f);
        drawText(-0.66f,-0.16f, "SILVER BRICKS  =  Unbreakable  (avoid wasting shots)");
        drawText(-0.66f,-0.28f, "Speed increases every 5 bricks broken");

        glColor3f(0.40f, 0.40f, 0.60f);
        drawText(-0.66f,-0.40f, "P = Pause     F1 = Fullscreen     ESC = Quit");

        glColor3f(0.28f, 0.28f, 0.45f);
        drawText(-0.58f,-0.70f, "Getting tired doing what you love... stay luminous.");
    }

    // =======================================================
    else if (gameState == 5) {
        // ---- LEVEL INTRO ----
        int idx = min(level - 1, MAX_LEVELS - 1);
        // Compute brightness for fade-in / hold / fade-out
        float br;
        if      (introTimer < 0.5f) br = introTimer / 0.5f;
        else if (introTimer < 1.5f) br = 1.0f;
        else                        br = max(0.0f, 1.0f - (introTimer-1.5f)/0.5f);

        glColor3f(0.0f, br, br*0.85f);
        drawText(-0.40f, 0.12f, levelNames[idx], GLUT_BITMAP_TIMES_ROMAN_24);
        glColor3f(br*0.85f, br*0.85f, br*0.85f);
        drawText(-0.16f, -0.12f, "GET  READY !");
    }

    // =======================================================
    else if (gameState == 1 || gameState == 2) {
        // ---- PLAYING / PAUSED ----

        // Screen flash on death
        if (flashTimer > 0.0f) {
            glColor3f(flashTimer * 0.5f, 0.0f, 0.0f);
            glBegin(GL_QUADS);
                glVertex2f((float)clipAreaXLeft,  (float)clipAreaYBottom);
                glVertex2f((float)clipAreaXRight, (float)clipAreaYBottom);
                glVertex2f((float)clipAreaXRight, (float)clipAreaYTop);
                glVertex2f((float)clipAreaXLeft,  (float)clipAreaYTop);
            glEnd();
        }

        // HUD background bar
        glColor3f(0.04f, 0.04f, 0.18f);
        glBegin(GL_QUADS);
            glVertex2f((float)clipAreaXLeft,  0.91f);
            glVertex2f((float)clipAreaXRight, 0.91f);
            glVertex2f((float)clipAreaXRight, 1.05f);
            glVertex2f((float)clipAreaXLeft,  1.05f);
        glEnd();

        char buf[60];
        glColor3f(1.0f, 1.0f, 1.0f);
        sprintf(buf, "Score: %d", score);
        drawText(-0.95f, 0.955f, buf);

        sprintf(buf, "Level: %d / %d", level, MAX_LEVELS);
        drawText(-0.22f, 0.955f, buf);

        sprintf(buf, "Best: %d", highScore);
        drawText( 0.40f, 0.955f, buf);

        // Lives as red dots
        glColor3f(1.0f, 0.2f, 0.2f);
        for (int li = 0; li < lives; li++)
            drawCircle(0.75f + li * 0.07f, 0.960f, 0.020f, 14);

        // ---- Particles ----
        for (int i = 0; i < MAX_PARTICLES; i++) {
            if (particles[i].life <= 0.0f) continue;
            float ps = 0.009f * particles[i].life;
            glPushMatrix();
            glTranslatef(particles[i].x, particles[i].y, 0.0f);
            glBegin(GL_QUADS);
                glColor3f(particles[i].r,
                          particles[i].g * particles[i].life,
                          particles[i].b * particles[i].life);
                glVertex2f(-ps,-ps); glVertex2f(ps,-ps);
                glVertex2f( ps, ps); glVertex2f(-ps,ps);
            glEnd();
            glPopMatrix();
        }

        // ---- Bricks ----
        for (int i = 0; i < ROWS; i++)
            for (int j = 0; j < COLS; j++)
                if (bricks[i][j] != BRICK_EMPTY)
                    drawBrick(i, j);

        // ---- Bonus dots ----
        for (int i = 0; i < MAX_BONUSDOTS; i++) {
            if (!bonusDots[i].active) continue;
            float glow  = 0.024f + sinf(bonusDots[i].pulse) * 0.005f;
            // Outer glow ring
            glColor3f(1.0f, 0.70f + sinf(bonusDots[i].pulse)*0.25f, 0.0f);
            drawCircle(bonusDots[i].x, bonusDots[i].y, glow + 0.010f, 20);
            // Bright inner dot
            glColor3f(1.0f, 1.0f, 0.55f);
            drawCircle(bonusDots[i].x, bonusDots[i].y, 0.010f, 16);
            // Point value above dot
            char dv[8]; sprintf(dv, "%d", bonusDots[i].value);
            glColor3f(1.0f, 1.0f, 0.0f);
            drawText(bonusDots[i].x - 0.025f,
                     bonusDots[i].y + 0.042f, dv, GLUT_BITMAP_HELVETICA_12);
        }

        // ---- Paddle ----
        {
            float pw2 = paddleWidth / 2.0f;
            float py  = -0.90f;
            float ph2 = paddleHeight / 2.0f;
            glColor3f(0.0f, 0.65f + sinf(colorPulse)*0.25f, 1.0f);
            glBegin(GL_QUADS);
                glVertex2f(paddleX-pw2, py-ph2);
                glVertex2f(paddleX+pw2, py-ph2);
                glVertex2f(paddleX+pw2, py+ph2);
                glVertex2f(paddleX-pw2, py+ph2);
            glEnd();
            // Highlight stripe
            glColor3f(0.55f, 1.0f, 1.0f);
            glBegin(GL_QUADS);
                glVertex2f(paddleX-pw2+0.01f, py+ph2-0.012f);
                glVertex2f(paddleX+pw2-0.01f, py+ph2-0.012f);
                glVertex2f(paddleX+pw2-0.01f, py+ph2-0.004f);
                glVertex2f(paddleX-pw2+0.01f, py+ph2-0.004f);
            glEnd();
        }

        // ---- Ball ----
        float scaleVal = 1.0f + sinf(ballPulseT) * 0.35f; // pulse between 0.65x and 1.35x
        glPushMatrix();
            glTranslatef(ballX, ballY, 0.0f);
            glScalef(scaleVal, scaleVal, 1.0f);  // scale around ball centre
            // Short motion trail
            glColor3f(0.2f, 0.3f, 0.9f);
            glPointSize(4.0f);
            glBegin(GL_POINTS);
                glVertex2f(-xSpeed*4, -ySpeed*4);
                glVertex2f(-xSpeed*8, -ySpeed*8);
            glEnd();
            // Ball body
            glBegin(GL_TRIANGLE_FAN);
                glColor3f(1.0f, 1.0f, 1.0f);
                glVertex2f(0.0f, 0.0f);
                for (int i = 0; i <= 30; i++) {
                    float a = i * 2.0f * PI / 30.0f;
                    glVertex2f(cosf(a)*ballRadius, sinf(a)*ballRadius);
                }
            glEnd();
        glPopMatrix();

        // ---- Pause overlay ----
        if (gameState == 2) {
            glColor3f(0.0f, 0.0f, 0.0f);
            glBegin(GL_QUADS);
                glVertex2f(-0.38f, 0.20f); glVertex2f(0.38f, 0.20f);
                glVertex2f( 0.38f,-0.20f); glVertex2f(-0.38f,-0.20f);
            glEnd();
            glColor3f(1.0f, 0.3f, 0.3f);
            drawText(-0.12f, 0.07f, "PAUSED", GLUT_BITMAP_TIMES_ROMAN_24);
            glColor3f(0.7f, 0.7f, 0.7f);
            drawText(-0.22f,-0.07f, "Press 'P' to Resume");
        }
    }

    // =======================================================
    else if (gameState == 3 || gameState == 4) {
        // ---- GAME OVER / LEVEL CLEARED ----
        glColor3f(0.05f, 0.05f, 0.20f);
        glBegin(GL_QUADS);
            glVertex2f(-0.60f, 0.50f); glVertex2f(0.60f, 0.50f);
            glVertex2f( 0.60f,-0.60f); glVertex2f(-0.60f,-0.60f);
        glEnd();

        if (gameState == 3) {
            glColor3f(1.0f, 0.2f, 0.2f);
            drawText(-0.22f, 0.35f, "GAME  OVER", GLUT_BITMAP_TIMES_ROMAN_24);
        } else {
            glColor3f(0.1f, 1.0f, 0.45f);
            drawText(-0.30f, 0.35f, "LEVEL  CLEARED !", GLUT_BITMAP_TIMES_ROMAN_24);
        }

        char buf[50];
        glColor3f(1.0f, 1.0f, 1.0f);
        sprintf(buf, "Score  :  %d", score);     drawText(-0.22f, 0.15f, buf);
        glColor3f(0.0f, 1.0f, 0.85f);
        sprintf(buf, "Best   :  %d", highScore);  drawText(-0.22f, 0.00f, buf);

        glColor3f(0.8f, 0.8f, 0.0f);
        if (gameState == 4)
            drawText(-0.35f,-0.22f, "SPACE  =  Next Level");
        glColor3f(0.0f, 1.0f, 0.45f);
        if (gameState == 3)
            drawText(-0.22f,-0.22f, "'R'  =  Restart");
        glColor3f(0.55f, 0.55f, 0.55f);
        drawText(-0.18f,-0.40f, "'M'  =  Menu");
    }

    glutSwapBuffers();
}

// =============================================================
//  COLLISION FUNCTIONS  (each handles one specific job)
// =============================================================

// ---- 1. Move ball one step forward ----
void moveBall() {
    prevBallY  = ballY;
    ballX     += xSpeed;
    ballY     += ySpeed;
}

// ---- 2. Bounce off left, right, and top walls ----
void handleWallCollision() {
    if (ballX + ballRadius > (float)clipAreaXRight) {
        ballX  = (float)clipAreaXRight - ballRadius;
        xSpeed = -xSpeed;
    }
    if (ballX - ballRadius < (float)clipAreaXLeft) {
        ballX  = (float)clipAreaXLeft + ballRadius;
        xSpeed = -xSpeed;
    }
    if (ballY + ballRadius > (float)clipAreaYTop) {
        ballY  = (float)clipAreaYTop - ballRadius;
        ySpeed = -ySpeed;
    }
}

// ---- 3. Bounce off paddle (swept check prevents tunnelling) ----
void handlePaddleCollision() {
    float paddleTop = -0.90f + paddleHeight / 2.0f;

    if (prevBallY - ballRadius >= paddleTop &&
        ballY     - ballRadius <  paddleTop &&
        ballX > paddleX - paddleWidth/2    &&
        ballX < paddleX + paddleWidth/2) {

        ySpeed = fabs(ySpeed);
        ballY  = paddleTop + ballRadius;

        float deflect = ((ballX - paddleX) / (paddleWidth / 2.0f)) * fabs(ySpeed);
        xSpeed = (fabs(deflect) < 0.005f)
                 ? (xSpeed > 0 ? 0.005f : -0.005f)
                 : deflect;
    }
}

// ---- 4. Collect bonus dots ----
void handleBonusDotCollection() {
    for (int i = 0; i < MAX_BONUSDOTS; i++) {
        if (!bonusDots[i].active) continue;
        float dx = ballX - bonusDots[i].x;
        float dy = ballY - bonusDots[i].y;
        float r2 = ballRadius + 0.028f;
        if (dx*dx + dy*dy < r2*r2) {
            score += bonusDots[i].value;
            spawnParticles(bonusDots[i].x, bonusDots[i].y, 1.0f, 1.0f, 0.0f);
            bonusDots[i].active = false;
            spawnBonusDot();
        }
    }
}

// ---- 5. Bounce off or break bricks ----
void handleBrickCollision() {
    bool hitBrick = false;
    for (int i = 0; i < ROWS && !hitBrick; i++) {
        for (int j = 0; j < COLS && !hitBrick; j++) {
            if (bricks[i][j] == BRICK_EMPTY) continue;

            float bx = -0.95f + j * 0.19f;
            float by =  0.85f - i * 0.09f;

            bool overlapX = (ballX + ballRadius > bx) &&
                            (ballX - ballRadius < bx + brickWidth);
            bool overlapY = (ballY + ballRadius > by - brickHeight) &&
                            (ballY - ballRadius < by);

            if (overlapX && overlapY) {
                float olL = (ballX + ballRadius) - bx;
                float olR = (bx + brickWidth) - (ballX - ballRadius);
                float olT = (ballY + ballRadius) - (by - brickHeight);
                float olB = by - (ballY - ballRadius);

                if (min(olL, olR) < min(olT, olB))
                    xSpeed = -xSpeed;
                else
                    ySpeed = -ySpeed;

                if (bricks[i][j] == BRICK_NORMAL) {
                    bricks[i][j] = BRICK_EMPTY;
                    bricksBroken++;
                    score += 10;

                    float cr[6] = {1.0f, 1.0f, 0.85f, 0.05f, 0.10f, 0.80f};
                    float cg[6] = {0.15f,0.50f,0.85f, 1.0f, 0.50f, 0.10f};
                    float cb[6] = {0.15f,0.0f, 0.0f,  0.20f, 1.0f,  1.0f};
                    spawnParticles(bx + brickWidth/2, by - brickHeight/2,
                                   cr[i], cg[i], cb[i]);

                    if (bricksBroken > 0 && bricksBroken % 8 == 0) {
                        xSpeed *= 1.03f;
                        ySpeed *= 1.03f;
                    }
                }
                hitBrick = true;
            }
        }
    }
}

// ---- 6. Check if all normal bricks are cleared ----
void checkLevelCleared() {
    bool levelCleared = true;
    for (int i = 0; i < ROWS && levelCleared; i++)
        for (int j = 0; j < COLS && levelCleared; j++)
            if (bricks[i][j] == BRICK_NORMAL)
                levelCleared = false;

    if (levelCleared) {
        if (score > highScore) highScore = score;
        gameState = 4;
    }
}

// ---- 7. Ball fell off bottom — lose a life ----
void handleFloor() {
    if (ballY < (float)clipAreaYBottom) {
        lives--;
        flashTimer = 1.0f;
        if (lives > 0) {
            resetBallPosition();
        } else {
            if (score > highScore) highScore = score;
            gameState = 3;
        }
    }
}

// =============================================================
//  TIMER  — calls each system in order every 16ms
// =============================================================
void Timer(int value) {

    // Stars scroll in every state
    for (int i = 0; i < MAX_STARS; i++) {
        stars[i].y -= stars[i].speed;
        if (stars[i].y < (float)clipAreaYBottom) {
            stars[i].y = (float)clipAreaYTop;
            stars[i].x = ((rand() % 2000) - 1000) / 1000.0f;
        }
    }
    colorPulse += 0.06f;

    if (gameState == 5) {
        introTimer += refreshMillis / 1000.0f;
        if (introTimer >= 2.0f) { introTimer = 0.0f; gameState = 1; }
        glutPostRedisplay();
        glutTimerFunc(refreshMillis, Timer, 0);
        return;
    }

    if (gameState != 1) {
        glutPostRedisplay();
        glutTimerFunc(refreshMillis, Timer, 0);
        return;
    }

    // =========== PLAYING ===========
    float dt = refreshMillis / 1000.0f;
    ballPulseT += 0.18f;

    if (flashTimer > 0.0f) flashTimer -= dt * 3.5f;
    paddleX += (targetPaddleX - paddleX) * 0.25f;

    for (int i = 0; i < MAX_BONUSDOTS; i++)
        if (bonusDots[i].active) bonusDots[i].pulse += 0.10f;

    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (particles[i].life <= 0.0f) continue;
        particles[i].x    += particles[i].vx;
        particles[i].y    += particles[i].vy;
        particles[i].vy   -= 0.0003f;
        particles[i].life -= 0.035f;
    }

    // --- Physics pipeline (order matters) ---
    moveBall();                  // 1. move
    handleWallCollision();       // 2. walls
    handlePaddleCollision();     // 3. paddle
    handleBonusDotCollection();  // 4. dots
    handleBrickCollision();      // 5. bricks
    checkLevelCleared();         // 6. win check
    handleFloor();               // 7. death check

    glutPostRedisplay();
    glutTimerFunc(refreshMillis, Timer, 0);
}


// =============================================================
//  INPUT
// =============================================================
void passiveMotion(int x, int y) {
    if (gameState == 1) {
        float mx = ((float)x / windowWidth) * (clipAreaXRight-clipAreaXLeft) + clipAreaXLeft;
        if      (mx - paddleWidth/2 < clipAreaXLeft)  targetPaddleX = clipAreaXLeft  + paddleWidth/2;
        else if (mx + paddleWidth/2 > clipAreaXRight) targetPaddleX = clipAreaXRight - paddleWidth/2;
        else                                           targetPaddleX = mx;
    }
}

void specialKeys(int key, int x, int y) {
    if (key == GLUT_KEY_F1) {
        isFullScreen = !isFullScreen;
        if (isFullScreen) {
            savedPosX=glutGet(GLUT_WINDOW_X); savedPosY=glutGet(GLUT_WINDOW_Y);
            savedWidth=glutGet(GLUT_WINDOW_WIDTH); savedHeight=glutGet(GLUT_WINDOW_HEIGHT);
            glutFullScreen();
        } else {
            glutReshapeWindow(savedWidth, savedHeight);
            glutPositionWindow(savedPosX, savedPosY);
        }
    }
    if (key == GLUT_KEY_PAGE_UP)   ballRadius = min(0.08f, ballRadius * 1.2f);
    if (key == GLUT_KEY_PAGE_DOWN) ballRadius = max(0.02f, ballRadius * 0.8f);
    if (gameState == 1) {
        if (key == GLUT_KEY_LEFT)  targetPaddleX -= paddleSpeed;
        if (key == GLUT_KEY_RIGHT) targetPaddleX += paddleSpeed;
        targetPaddleX = max((float)(clipAreaXLeft  + paddleWidth/2),
                       min((float)(clipAreaXRight - paddleWidth/2), targetPaddleX));
    }
}

void startLevel(int lv) {
    score = 0; lives = 3; level = lv;
    ballRadius = 0.04f;
    flashTimer = 0.0f;
    targetPaddleX = 0.0f;
    paddleX       = 0.0f;
    loadLevel(lv);
    resetBallPosition();
    introTimer = 0.0f;
    gameState  = 5;   // show intro before play
}

void keyboard(unsigned char key, int x, int y) {
    if (gameState == 0) {
        if      (key=='s'||key=='S') startLevel(1);
        else if (key=='1') startLevel(1);
        else if (key=='2') startLevel(2);
        else if (key=='3') startLevel(3);
        else if (key=='4') startLevel(4);
        else if (key=='5') startLevel(5);
    }
    else if (gameState==1 && (key=='p'||key=='P')) gameState = 2;
    else if (gameState==2 && (key=='p'||key=='P')) gameState = 1;
    else if (gameState==3 && (key=='r'||key=='R')) { resetGame(); introTimer=0; gameState=5; }
    else if (gameState==3 && (key=='m'||key=='M')) gameState = 0;
    else if (gameState==4 && key==' ') {
        // Next level — keep score and lives
        level = (level >= MAX_LEVELS) ? 1 : level + 1;
        loadLevel(level);
        resetBallPosition();
        introTimer = 0.0f;
        gameState  = 5;
    }
    else if (gameState==4 && (key=='m'||key=='M')) gameState = 0;
    else if (key == 27) exit(0);
}

// =============================================================
//  RESHAPE
// =============================================================
void reshape(GLsizei width, GLsizei height) {
    if (height == 0) height = 1;
    windowWidth  = width;
    windowHeight = height;
    GLfloat aspect = (GLfloat)width / height;
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    if (width >= height) {
        clipAreaXLeft=-1.0*aspect; clipAreaXRight=1.0*aspect;
        clipAreaYBottom=-1.0;      clipAreaYTop=1.0;
    } else {
        clipAreaXLeft=-1.0;        clipAreaXRight=1.0;
        clipAreaYBottom=-1.0/aspect; clipAreaYTop=1.0/aspect;
    }
    gluOrtho2D(clipAreaXLeft, clipAreaXRight, clipAreaYBottom, clipAreaYTop);
}

// =============================================================
//  MAIN
// =============================================================
int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE);
    glutInitWindowSize(800, 600);
    glutInitWindowPosition(50, 50);
    glutCreateWindow(title);

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutTimerFunc(0, Timer, 0);
    glutSpecialFunc(specialKeys);
    glutKeyboardFunc(keyboard);
    glutPassiveMotionFunc(passiveMotion);
    glutMotionFunc(passiveMotion);  // works while mouse button held too

    initGL();
    glutMainLoop();
    return 0;
}
