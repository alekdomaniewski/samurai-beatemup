#define _USE_MATH_DEFINES
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// config
#define LOGICAL_WIDTH 640
#define LOGICAL_HEIGHT 480
#define WINDOW_SCALE 1.8
#define SCREEN_WIDTH (int)(LOGICAL_WIDTH * WINDOW_SCALE)
#define SCREEN_HEIGHT (int)(LOGICAL_HEIGHT * WINDOW_SCALE)

#define GRAVITY 1900.0

// PLAYER BOUNDARY
#define FLOOR_MIN_Y 230
// ENEMY BOUNDARY
#define ENEMY_MIN_Y 340
#define FLOOR_MAX_Y 470

// DEATH DELAY (Seconds)
#define DEATH_DELAY 10.0

#define MAX_PROJECTILES 20

enum GameState {
    STATE_MENU,
    STATE_GAME,
    STATE_GAMEOVER,
    STATE_WIN,
    STATE_NAME_INPUT,
    STATE_HIGHSCORES
};
enum EntityState {
    IDLE,
    WALK,
    RUN,
    JUMP,
    ATTACK_LIGHT,
    ATTACK_HEAVY,
    ATTACK_SPECIAL,
    ATTACK_SPECIAL2,
    DASH_ATTACK,
    HURT,
    DEAD,
    SHIELD
};
enum EnemyType { CHASER, CHARGER, SMALL_DRAGON, DEMON };

typedef struct {
    double x, y;
    int w, h;
} Obstacle;

typedef struct {
    double x, y, z;
    double vx, vy, vz;
    int hp, maxHp;
    EntityState state;
    EnemyType type;
    double stateTimer;
    double enemyattackcooldown;
    int active;
    int facing;
} Entity;

typedef struct {
    double x, y;
    double vx, vy;
    int facing;
    int active;
    double lifetime;
    int frameWidth;
    int frameHeight;
} Projectile;

typedef struct {
    SDL_Surface *img;
    double scrollSpeed;
    int yOffset;
} ParallaxLayer;

typedef struct {
    // High Score Data
    char playerName[32];
    int nameLen;

    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *scrtex;
    SDL_Surface *screen;
    SDL_Surface *charset;

    // Menu Background
    SDL_Surface *menuBg;
    SDL_Surface *highscoresBg;

    int logicalW;
    int logicalH;

    ParallaxLayer bgLayers[8];

    // Player Sprites
    SDL_Surface *pIdle_R, *pIdle_L;
    SDL_Surface *pRun_R, *pRun_L;
    SDL_Surface *pJump_R, *pJump_L;
    SDL_Surface *pAtk1_R, *pAtk1_L; // Light (Q)
    SDL_Surface *pAtk2_R, *pAtk2_L; // Heavy (E)

    // Special Attack 1 (Q-E-Q)
    SDL_Surface *pAtk3_R, *pAtk3_L;
    // Special Attack 2 (Q-Q-E)
    SDL_Surface *pAtk4_R, *pAtk4_L;

    SDL_Surface *pShield_R, *pShield_L;

    // Player Hurt/Dead sprites
    SDL_Surface *pHurt_R, *pHurt_L;
    SDL_Surface *pDead_R, *pDead_L;

    // Enemy Sprites
    SDL_Surface *eWalk;
    SDL_Surface *eAtk;
    SDL_Surface *eHurt;
    SDL_Surface *eDead;

    // Dragon
    SDL_Surface *dIdle_L, *dIdle_R, *dWalk_L, *dWalk_R, *dAtk_L, *dAtk_R;
    SDL_Surface *dFire_L, *dFire_R, *dHurt_L, *dHurt_R, *dDead_L, *dDead_R;

    // Lizard
    SDL_Surface *lIdle_L, *lIdle_R, *lWalk_L, *lWalk_R, *lAtk_L, *lAtk_R;
    SDL_Surface *lHurt_L, *lHurt_R, *lDead_L, *lDead_R;

    // Demon
    SDL_Surface *dmIdle_L, *dmIdle_R, *dmWalk_L, *dmWalk_R, *dmAtk_L, *dmAtk_R;
    SDL_Surface *dmHurt_L, *dmHurt_R, *dmDead_L, *dmDead_R;

    // Projectiles
    Projectile projectiles[MAX_PROJECTILES];

    int t1, t2;
    double delta, worldTime;
    int quit;
    GameState globalState;
    Entity player;
    Entity *enemies;
    int enemyCount;
    int score;
    double cameraX;
    int stageWidth;
    int black, green, darkGreen, red, blue, white, yellow;

    // Rocks
    SDL_Surface *rockImg;
    Obstacle *obstacles;
    int obstacleCount;

    // Combo System
    int comboBuffer[10];
    int comboCount;
    double comboTimer;

    // Visuals
    SDL_Surface *comboText;
    double comboTextTimer;

    // Hit Counter Images & Logic
    SDL_Surface *hitTextImg;  // "HIT"
    SDL_Surface *xImg;        // "X"
    SDL_Surface *numImgs[10]; // "0"-"9"
    int hitStreak;            // Current Streak
    double hitStreakTimer;    // Reset streak if too slow

    // Developer Mode
    int devMode;

} GameContext;

// TOOLS

void DrawString(SDL_Surface *screen, int x, int y, const char *text, SDL_Surface *charset) {
    int px, py, c;
    SDL_Rect s, d;
    s.w = 8;
    s.h = 8;
    d.w = 8;
    d.h = 8;
    while (*text) {
        c = *text & 255;
        px = (c % 16) * 8;
        py = (c / 16) * 8;
        s.x = px;
        s.y = py;
        d.x = x;
        d.y = y;
        SDL_BlitSurface(charset, &s, screen, &d);
        x += 8;
        text++;
    }
}

void DrawBox(SDL_Surface *screen, int x, int y, int w, int h, Uint32 fill) {
    SDL_Rect r = {x, y, w, h};
    SDL_FillRect(screen, &r, fill);
}

void AutoColorKey(SDL_Surface *s) {
    if (!s)
        return;
    if (SDL_LockSurface(s) < 0)
        return;
    Uint32 *pixels = (Uint32 *)s->pixels;
    Uint32 keyColor = pixels[0];
    SDL_UnlockSurface(s);
    SDL_SetColorKey(s, SDL_TRUE, keyColor);
}

SDL_Surface *ScaleSurface(SDL_Surface *src, float ratio) {
    if (!src)
        return NULL;
    AutoColorKey(src);
    int newW = (int)(src->w * ratio);
    int newH = (int)(src->h * ratio);
    SDL_Surface *dest =
        SDL_CreateRGBSurface(0, newW, newH, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
    if (!dest)
        return NULL;
    SDL_Rect destRect = {0, 0, newW, newH};
    SDL_BlitScaled(src, NULL, dest, &destRect);
    SDL_FreeSurface(src);
    return dest;
}

//  FLIP FUNCTION
SDL_Surface *FlipAnim(SDL_Surface *sfc, int frames) {
    if (!sfc)
        return NULL;
    SDL_Surface *result =
        SDL_CreateRGBSurface(0, sfc->w, sfc->h, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
    if (!result)
        return NULL;

    if (SDL_LockSurface(sfc) < 0) {
        SDL_FreeSurface(result);
        return NULL;
    }
    if (SDL_LockSurface(result) < 0) {
        SDL_UnlockSurface(sfc);
        SDL_FreeSurface(result);
        return NULL;
    }

    Uint32 *srcPixels = (Uint32 *)sfc->pixels;
    Uint32 *dstPixels = (Uint32 *)result->pixels;

    int frameW = sfc->w / frames;
    int h = sfc->h;

    for (int f = 0; f < frames; f++) {
        int offset = f * frameW;
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < frameW; x++) {
                int srcIdx = y * sfc->w + (offset + x);
                int dstIdx = y * sfc->w + (offset + (frameW - 1 - x));
                dstPixels[dstIdx] = srcPixels[srcIdx];
            }
        }
    }

    SDL_UnlockSurface(sfc);
    SDL_UnlockSurface(result);
    AutoColorKey(result);
    return result;
}

SDL_Surface *FlipSurface(SDL_Surface *sfc) { return FlipAnim(sfc, 1); }

SDL_Surface *LoadStitchedAnim(const char *basePath, int frames) {
    char path[256];
    SDL_Surface *stitched = NULL;
    int w = 0, h = 0;
    for (int i = 1; i <= frames; i++) {
        snprintf(path, 256, "%s%d.bmp", basePath, i);
        SDL_Surface *tmp = SDL_LoadBMP(path);
        if (!tmp)
            continue;
        AutoColorKey(tmp);
        if (i == 1) {
            w = tmp->w;
            h = tmp->h;
            stitched = SDL_CreateRGBSurface(0, w * frames, h, 32, 0x00FF0000, 0x0000FF00,
                                            0x000000FF, 0xFF000000);
            if (stitched)
                SDL_FillRect(stitched, NULL, 0x00000000);
        }
        if (stitched) {
            SDL_Rect dest = {(i - 1) * w, 0, w, h};
            SDL_BlitSurface(tmp, NULL, stitched, &dest);
        }
        SDL_FreeSurface(tmp);
    }
    if (stitched)
        SDL_SetColorKey(stitched, SDL_TRUE, 0x00000000);
    return stitched;
}

//  HIGH SCORE SYSTEM

typedef struct {
    char name[32];
    int score;
} HighScore;

void SaveScore(const char *name, int score) {
    FILE *f = fopen("scores.txt", "a");
    if (f) {
        fprintf(f, "%s %d\n", name, score);
        fclose(f);
    }
}

int compareScores(const void *a, const void *b) {
    HighScore *sa = (HighScore *)a;
    HighScore *sb = (HighScore *)b;
    return sb->score - sa->score;
}

void DrawHighScores(GameContext *ctx) {
    if (ctx->highscoresBg) {
        SDL_Rect destRect = {0, 0, ctx->logicalW, ctx->logicalH};
        SDL_BlitScaled(ctx->highscoresBg, NULL, ctx->screen, &destRect);
    } else {
        SDL_FillRect(ctx->screen, NULL, 0x1a1a2e);
    }

    FILE *f = fopen("scores.txt", "r");
    if (!f) {
        DrawString(ctx->screen, 200, 100, "NO SCORES YET", ctx->charset);
        DrawString(ctx->screen, 180, 400, "PRESS ESC TO RETURN", ctx->charset);
        return;
    }

    HighScore scores[100];
    int count = 0;
    while (fscanf(f, "%31s %d", scores[count].name, &scores[count].score) == 2) {
        count++;
        if (count >= 100)
            break;
    }
    fclose(f);

    qsort(scores, count, sizeof(HighScore), compareScores);

    int y = 150;
    char buf[64];
    for (int i = 0; i < count && i < 10; i++) {
        snprintf(buf, 64, "%d. %s  %d", i + 1, scores[i].name, scores[i].score);
        int textLen = strlen(buf);
        int textWidth = textLen * 8;
        int centerX = (ctx->logicalW - textWidth) / 2;
        DrawString(ctx->screen, centerX, y, buf, ctx->charset);
        y += 25;
    }

    DrawString(ctx->screen, 180, 400, "PRESS ESC TO RETURN", ctx->charset);
}

// PROJECTILE FUNCTIONS
void SpawnProjectile(GameContext *ctx, double x, double y, int facing, int frameW, int frameH) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (!ctx->projectiles[i].active) {
            ctx->projectiles[i].x = x;
            ctx->projectiles[i].y = y;
            ctx->projectiles[i].vx = facing * 300;
            ctx->projectiles[i].vy = 0;
            ctx->projectiles[i].facing = facing;
            ctx->projectiles[i].active = 1;
            ctx->projectiles[i].lifetime = 2.0;
            ctx->projectiles[i].frameWidth = frameW;
            ctx->projectiles[i].frameHeight = frameH;
            break;
        }
    }
}

void UpdateProjectiles(GameContext *ctx) {
    Entity *p = &ctx->player;

    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (!ctx->projectiles[i].active)
            continue;

        Projectile *proj = &ctx->projectiles[i];

        proj->x += proj->vx * ctx->delta;
        proj->y += proj->vy * ctx->delta;
        proj->lifetime -= ctx->delta;

        if (proj->lifetime <= 0 || proj->x < 0 || proj->x > ctx->stageWidth) {
            proj->active = 0;
            continue;
        }

        int projLeft = (int)proj->x - (proj->frameWidth / 2);
        int projRight = (int)proj->x + (proj->frameWidth / 2);
        int projTop = (int)proj->y - proj->frameHeight;
        int projBottom = (int)proj->y;

        int playerLeft = (int)p->x - 20;
        int playerRight = (int)p->x + 20;
        int playerTop = (int)(p->y - p->z) - 60;
        int playerBottom = (int)(p->y - p->z);

        if (projRight > playerLeft && projLeft < playerRight && projBottom > playerTop &&
            projTop < playerBottom) {

            if (p->state != SHIELD && p->state != HURT && p->state != DEAD && p->z < 30) {
                p->hp -= 5;
                p->state = HURT;
                p->stateTimer = 1.0;
                // Reset streak on hit
                ctx->hitStreak = 0;
            }
            proj->active = 0;
        }
    }
}

void DrawProjectiles(GameContext *ctx) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (!ctx->projectiles[i].active)
            continue;

        Projectile *proj = &ctx->projectiles[i];
        SDL_Surface *fireAnim = (proj->facing == 1) ? ctx->dFire_L : ctx->dFire_R;

        if (fireAnim) {
            int fFrames = 9;
            double animSpeed = 0.1;
            int currentFrame = (int)(ctx->worldTime / animSpeed) % fFrames;

            int fW = fireAnim->w / fFrames;
            int fH = fireAnim->h;

            int fireX = (int)(proj->x - ctx->cameraX) - (fW / 2);
            int fireY = (int)proj->y - fH;

            SDL_Rect fSrc = {currentFrame * fW, 0, fW, fH};
            SDL_Rect fDst = {fireX, fireY, fW, fH};
            SDL_BlitSurface(fireAnim, &fSrc, ctx->screen, &fDst);
        }
    }
}

// FILE I/O

int load_stage(GameContext *ctx, const char *filename) {
    FILE *file = fopen(filename, "r");
    if (file == NULL)
        return 0;

    int totalObjects;
    // Read Width and Total Object Count (Enemies + Rocks)
    if (fscanf(file, "%d %d", &ctx->stageWidth, &totalObjects) != 2) {
        fclose(file);
        return 0;
    }

    // Count Rocks (Type 0) vs Enemies
    int countRocks = 0;
    int countEnemies = 0;
    int type, sx, sy;
    long dataStartPos = ftell(file);

    for (int i = 0; i < totalObjects; i++) {
        fscanf(file, "%d %d %d", &type, &sx, &sy);
        if (type == 0)
            countRocks++;
        else
            countEnemies++;
    }

    // Allocate Memory
    ctx->obstacleCount = countRocks;
    ctx->enemyCount = countEnemies;

    if (ctx->obstacles)
        free(ctx->obstacles);
    if (countRocks > 0)
        ctx->obstacles = (Obstacle *)malloc(countRocks * sizeof(Obstacle));
    else
        ctx->obstacles = NULL;

    if (ctx->enemies)
        free(ctx->enemies);
    if (countEnemies > 0)
        ctx->enemies = (Entity *)malloc(countEnemies * sizeof(Entity));
    else
        ctx->enemies = NULL;

    // Load Data
    fseek(file, dataStartPos, SEEK_SET);

    int eIdx = 0;
    int rIdx = 0;

    for (int i = 0; i < totalObjects; i++) {
        fscanf(file, "%d %d %d", &type, &sx, &sy);

        if (type == 0) {
            // LOAD ROCK
            ctx->obstacles[rIdx].x = (double)sx;
            ctx->obstacles[rIdx].y = (double)sy;
            ctx->obstacles[rIdx].w = 60; // Sized small for collision
            ctx->obstacles[rIdx].h = 25;
            rIdx++;
        } else {
            // LOAD ENEMY
            Entity *e = &ctx->enemies[eIdx];

            if (type == 3)
                e->type = DEMON;
            else if (type == 2)
                e->type = SMALL_DRAGON;
            else if (type == 1)
                e->type = CHARGER;
            else
                e->type = CHASER;

            e->x = (double)sx;
            e->y = (double)sy;
            e->z = 0;
            e->vx = 0;
            e->vy = 0;
            e->vz = 0;

            if (type == 3)
                e->hp = 20;
            else if (type == 2)
                e->hp = 40;
            else if (type == 1)
                e->hp = 30;
            else
                e->hp = 40;

            e->maxHp = e->hp;
            e->state = IDLE;
            e->stateTimer = 0;
            e->enemyattackcooldown = 0;
            e->active = 1;
            e->facing = -1;
            eIdx++;
        }
    }
    fclose(file);
    return 1;
}

void ResetGame(GameContext *ctx) {
    if (!load_stage(ctx, "stage.txt")) {
        ctx->stageWidth = 3000;
        ctx->enemyCount = 0;
        if (ctx->enemies)
            free(ctx->enemies);
        ctx->enemies = NULL;
    }
    ctx->score = 0;
    ctx->worldTime = 0;
    ctx->cameraX = 0;
    ctx->player.x = 100;
    ctx->player.y = 350;
    ctx->player.z = 0;
    ctx->player.vx = 0;
    ctx->player.vy = 0;
    ctx->player.vz = 0;
    ctx->player.hp = 100;
    ctx->player.maxHp = 100;
    ctx->player.state = IDLE;
    ctx->player.active = 1;
    ctx->player.facing = 1;

    // Reset buffer
    ctx->comboCount = 0;
    ctx->comboTimer = 0;
    ctx->comboTextTimer = 0;
    ctx->devMode = 0;
    ctx->hitStreak = 0;

    // Clear all projectiles
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        ctx->projectiles[i].active = 0;
    }
}

// RENDERING

void DrawEntity(GameContext *ctx, Entity *e) {
    SDL_Surface *currentAnim = NULL;
    int frames = 1;
    int speed = 100;
    int loop = 1;
    bool isEnemy = (e != &ctx->player);

    if (e->type == DEMON) {
        int useRight = (e->facing == 1);
        if (e->state == DEAD) {
            currentAnim = useRight ? ctx->dmDead_L : ctx->dmDead_R;
            frames = 6;
            speed = 150;
            loop = 0;
        } else if (e->state == HURT) {
            currentAnim = useRight ? ctx->dmHurt_L : ctx->dmHurt_R;
            frames = 2;
            speed = 150;
        } else if (e->state == ATTACK_SPECIAL || e->state == ATTACK_LIGHT) {
            currentAnim = useRight ? ctx->dmAtk_L : ctx->dmAtk_R;
            frames = 5;
            speed = 100;
            loop = 0;
        } else if (fabs(e->vx) > 10 || fabs(e->vy) > 10 || e->state == WALK || e->state == RUN) {
            currentAnim = useRight ? ctx->dmWalk_L : ctx->dmWalk_R;
            frames = 6;
            speed = 120;
        } else {
            currentAnim = useRight ? ctx->dmIdle_L : ctx->dmIdle_R;
            frames = 3;
            speed = 200;
        }
        if (!currentAnim)
            currentAnim = useRight ? ctx->dmIdle_L : ctx->dmIdle_R;
    } else if (e->type == SMALL_DRAGON) {
        int useRight = (e->facing == 1);
        if (e->state == DEAD) {
            currentAnim = useRight ? ctx->dDead_L : ctx->dDead_R;
            frames = 4;
            speed = 200;
            loop = 0;
        } else if (e->state == HURT) {
            currentAnim = useRight ? ctx->dHurt_L : ctx->dHurt_R;
            frames = 2;
            speed = 150;
        } else if (e->state == ATTACK_LIGHT) {
            currentAnim = useRight ? ctx->dAtk_L : ctx->dAtk_R;
            frames = 3;
            speed = 100;
            loop = 0;
        } else if (e->state == ATTACK_SPECIAL) {
            currentAnim = useRight ? ctx->dAtk_L : ctx->dAtk_R;
            frames = 3;
            speed = 100;
            loop = 1;
        } else if (fabs(e->vx) > 10 || fabs(e->vy) > 10 || e->state == WALK) {
            currentAnim = useRight ? ctx->dWalk_L : ctx->dWalk_R;
            frames = 4;
            speed = 150;
        } else {
            currentAnim = useRight ? ctx->dIdle_L : ctx->dIdle_R;
            frames = 3;
            speed = 200;
        }
        if (!currentAnim)
            currentAnim = useRight ? ctx->dIdle_L : ctx->dIdle_R;
    } else if (e->type == CHARGER) {
        int useRight = (e->facing == 1);
        if (e->state == DEAD) {
            currentAnim = useRight ? ctx->lDead_L : ctx->lDead_R;
            frames = 6;
            speed = 150;
            loop = 0;
        } else if (e->state == HURT) {
            currentAnim = useRight ? ctx->lHurt_L : ctx->lHurt_R;
            frames = 2;
            speed = 150;
        } else if (e->state == ATTACK_SPECIAL || e->state == ATTACK_LIGHT) {
            currentAnim = useRight ? ctx->lAtk_L : ctx->lAtk_R;
            frames = 5;
            speed = 80;
            loop = 0;
        } else if (fabs(e->vx) > 10 || fabs(e->vy) > 10 || e->state == RUN || e->state == WALK) {
            currentAnim = useRight ? ctx->lWalk_L : ctx->lWalk_R;
            frames = 6;
            speed = 120;
        } else {
            currentAnim = useRight ? ctx->lIdle_L : ctx->lIdle_R;
            frames = 3;
            speed = 200;
        }
        if (!currentAnim)
            currentAnim = useRight ? ctx->lIdle_L : ctx->lIdle_R;
    } else {
        // PLAYER LOGIC
        int useRight = (e->facing == 1);
        if (e->state == DEAD) {
            currentAnim = useRight ? ctx->pDead_R : ctx->pDead_L;
            frames = 3;
            speed = 300;
            loop = 0;
        } else if (e->state == HURT) {
            currentAnim = useRight ? ctx->pHurt_R : ctx->pHurt_L;
            frames = 2;
            speed = 100;
        } else if (e->state == ATTACK_LIGHT) {
            currentAnim = useRight ? ctx->pAtk1_R : ctx->pAtk1_L;
            frames = 6;
            speed = 60;
            loop = 0;
        } else if (e->state == ATTACK_HEAVY) {
            currentAnim = useRight ? ctx->pAtk2_R : ctx->pAtk2_L;
            frames = 4;
            speed = 100;
            loop = 0;
        }

        // Special Attack 1 (Q-E-Q)
        else if (e->state == ATTACK_SPECIAL) {
            currentAnim = useRight ? ctx->pAtk3_R : ctx->pAtk3_L;
            frames = 3;
            speed = 150;
            loop = 0;
        }
        // Special Attack 2 (Q-Q-E)
        else if (e->state == ATTACK_SPECIAL2) {
            currentAnim = useRight ? ctx->pAtk4_R : ctx->pAtk4_L;
            frames = 4;
            speed = 100;
            loop = 0;
        }
        // DASH ATTACK
        else if (e->state == DASH_ATTACK) {
            currentAnim = useRight ? ctx->pRun_R : ctx->pRun_L; // Reuse run sprite
            frames = 8;
            speed = 30; // Very fast
        }

        else if (e->state == SHIELD) {
            currentAnim = useRight ? ctx->pShield_R : ctx->pShield_L;
            frames = 2;
            speed = 200;
        } else if (e->z > 0) {
            currentAnim = useRight ? ctx->pJump_R : ctx->pJump_L;
            frames = 12;
            speed = 80;
            loop = 0;
        } else if (fabs(e->vx) > 10 || fabs(e->vy) > 10 || e->state == RUN || e->state == WALK) {
            currentAnim = useRight ? ctx->pRun_R : ctx->pRun_L;
            frames = 8;
            speed = 90;
        } else {
            currentAnim = useRight ? ctx->pIdle_R : ctx->pIdle_L;
            frames = 6;
            speed = 150;
        }
    }

    if (currentAnim) {
        int frameWidth = currentAnim->w / frames;
        int frameHeight = currentAnim->h;
        int currentFrame = 0;

        if (loop) {
            currentFrame = (int)(SDL_GetTicks() / speed) % frames;
        } else {
            if (e->state == DEAD) {
                if (e == &ctx->player) {
                    double timePassed = DEATH_DELAY - e->stateTimer;
                    double animDuration = 3.0;
                    if (timePassed < animDuration) {
                        currentFrame = (int)((timePassed / animDuration) * frames);
                    } else {
                        currentFrame = frames - 1;
                    }

                    if (e->facing == -1) {
                        currentFrame = (frames - 1) - currentFrame;
                    }
                } else {
                    currentFrame = frames - 1;
                }
            } else if (e->state == ATTACK_LIGHT || e->state == ATTACK_HEAVY ||
                       e->state == ATTACK_SPECIAL || e->state == ATTACK_SPECIAL2) {
                double maxDur = 0.5;
                if (e->state == ATTACK_LIGHT)
                    maxDur = 0.35;
                if (e->state == ATTACK_SPECIAL)
                    maxDur = 0.6; // Special 1 Duration
                if (e->state == ATTACK_SPECIAL2)
                    maxDur = 0.8; // Special 2 Duration

                if (e->type == SMALL_DRAGON && e->state == ATTACK_SPECIAL)
                    maxDur = 1.5;
                if (e->type == CHARGER && e->state == ATTACK_SPECIAL)
                    maxDur = 1.2;
                if (e->type == DEMON && e->state == ATTACK_SPECIAL)
                    maxDur = 0.8;

                double progress = 1.0 - (e->stateTimer / maxDur);
                currentFrame = (int)(progress * frames);
                if (currentFrame >= frames)
                    currentFrame = frames - 1;
            } else if (e->z > 0 && e->type != SMALL_DRAGON && e->state != ATTACK_LIGHT &&
                       e->state != ATTACK_HEAVY) {
                if (e->vz > 200)
                    currentFrame = 0;
                else if (e->vz > 0)
                    currentFrame = 2;
                else if (e->vz > -200)
                    currentFrame = 4;
                else
                    currentFrame = 6;
            }
        }
        if (currentFrame >= frames)
            currentFrame = frames - 1;
        if (currentFrame < 0)
            currentFrame = 0;

        SDL_Rect srcRect = {currentFrame * frameWidth, 0, frameWidth, frameHeight};
        SDL_Rect destRect;
        destRect.x = (int)(e->x - ctx->cameraX) - (frameWidth / 2);
        destRect.y = (int)(e->y - e->z) - frameHeight + 10;
        destRect.w = frameWidth;
        destRect.h = frameHeight;

        SDL_BlitSurface(currentAnim, &srcRect, ctx->screen, &destRect);

        // HEALTH BAR
        if (isEnemy && e->hp > 0 && e->state != DEAD) {
            int barW = 40;
            int barH = 5;
            int barX = destRect.x + (frameWidth / 2) - (barW / 2);
            int barY = destRect.y + 20;

            DrawBox(ctx->screen, barX - 1, barY - 1, barW + 2, barH + 2, ctx->black);
            DrawBox(ctx->screen, barX, barY, barW, barH, ctx->red);
            int hpW = (int)((e->hp / (float)e->maxHp) * barW);
            if (hpW < 0)
                hpW = 0;
            DrawBox(ctx->screen, barX, barY, hpW, barH, ctx->green);
        }
    } else {
        Uint32 c = isEnemy ? ctx->red : ctx->blue;
        DrawBox(ctx->screen, (int)(e->x - ctx->cameraX - 20), (int)(e->y - e->z - 60), 40, 60, c);
    }
}

// LOGIC

// Combo Helpers
void AddComboInput(GameContext *ctx, int inputType) {
    if (ctx->comboTimer > 1.0) {
        ctx->comboCount = 0;
    }
    if (ctx->comboCount < 10) {
        ctx->comboBuffer[ctx->comboCount++] = inputType;
        ctx->comboTimer = 0.0;
    } else {
        for (int i = 0; i < 9; i++)
            ctx->comboBuffer[i] = ctx->comboBuffer[i + 1];
        ctx->comboBuffer[9] = inputType;
    }
}

int CheckComboPattern(GameContext *ctx, int len, int *pattern) {
    if (ctx->comboCount < len)
        return 0;
    int startIdx = ctx->comboCount - len;
    for (int i = 0; i < len; i++) {
        if (ctx->comboBuffer[startIdx + i] != pattern[i]) {
            return 0;
        }
    }
    return 1;
}

void HandleInput(GameContext *ctx) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT)
            ctx->quit = 1;

        if (e.type == SDL_KEYDOWN) {
            // Toggle Developer Mode
            if (e.key.keysym.sym == SDLK_p) {
                ctx->devMode = !ctx->devMode;
            }

            // Register W for combos (3)
            if (e.key.keysym.sym == SDLK_w)
                AddComboInput(ctx, 3);

            if (e.key.keysym.sym == SDLK_ESCAPE) {
                if (ctx->globalState == STATE_GAME)
                    ctx->quit = 1;
                else if (ctx->globalState == STATE_MENU)
                    ctx->quit = 1;
                else
                    ctx->globalState = STATE_MENU;
            }

            if (ctx->globalState == STATE_NAME_INPUT) {
                if (e.key.keysym.sym == SDLK_BACKSPACE && ctx->nameLen > 0) {
                    ctx->playerName[--ctx->nameLen] = '\0';
                }
                if (e.key.keysym.sym == SDLK_RETURN && ctx->nameLen > 0) {
                    SaveScore(ctx->playerName, ctx->score);
                    SDL_StopTextInput();
                    ctx->globalState = STATE_HIGHSCORES;
                }
            }

            if (ctx->globalState == STATE_MENU) {
                if (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_n) {
                    ResetGame(ctx);
                    ctx->globalState = STATE_GAME;
                }
                if (e.key.keysym.sym == SDLK_h) {
                    ctx->globalState = STATE_HIGHSCORES;
                }
            }

            if (ctx->globalState == STATE_GAME) {
                if (e.key.keysym.sym == SDLK_n) {
                    ResetGame(ctx);
                }

                Entity *p = &ctx->player;
                // Attacks cannot be interrupted
                int isAttacking = (p->state == ATTACK_LIGHT || p->state == ATTACK_HEAVY ||
                                   p->state == ATTACK_SPECIAL || p->state == ATTACK_SPECIAL2 ||
                                   p->state == DASH_ATTACK);

                if (p->state != DEAD && p->state != HURT && !isAttacking) {

                    //  Q KEY (Light Attack)
                    if (e.key.keysym.sym == SDLK_q) {
                        AddComboInput(ctx, 1); // 1 = Q

                        // COMBO 1: Q -> E -> Q (1, 2, 1)
                        int comboQEQ[] = {1, 2, 1};
                        // COMBO 3: Q -> W -> Q (1, 3, 1) -> Dash Attack
                        int comboQWQ[] = {1, 3, 1};

                        if (CheckComboPattern(ctx, 3, comboQEQ)) {
                            p->state = ATTACK_SPECIAL;
                            p->stateTimer = 0.6;
                            ctx->comboCount = 0;
                            ctx->comboTextTimer = 2.0;
                        } else if (CheckComboPattern(ctx, 3, comboQWQ)) {
                            p->state = DASH_ATTACK;
                            p->stateTimer = 0.3; // Fast dash
                            ctx->comboCount = 0;
                            ctx->comboTextTimer = 2.0;
                        } else {
                            p->state = ATTACK_LIGHT;
                            p->stateTimer = 0.35;
                        }
                    }

                    //  E KEY (Heavy Attack)
                    if (e.key.keysym.sym == SDLK_e) {
                        AddComboInput(ctx, 2); // 2 = E

                        // COMBO 2: Q -> Q -> E (1, 1, 2)
                        int comboQQE[] = {1, 1, 2};

                        if (CheckComboPattern(ctx, 3, comboQQE)) {
                            p->state = ATTACK_SPECIAL2;
                            p->stateTimer = 0.8;
                            ctx->comboCount = 0;
                            ctx->comboTextTimer = 2.0;
                        } else {
                            p->state = ATTACK_HEAVY;
                            p->stateTimer = 0.50;
                        }
                    }

                    if (e.key.keysym.sym == SDLK_r) {
                        p->state = SHIELD;
                        p->vx = 0;
                        p->vy = 0;
                    }
                    if (e.key.keysym.sym == SDLK_SPACE && p->z <= 0)
                        p->vz = 700;
                }
            }
        }

        if (e.type == SDL_TEXTINPUT && ctx->globalState == STATE_NAME_INPUT) {
            int textLen = strlen(e.text.text);
            if (ctx->nameLen + textLen < 31) {
                strcat(ctx->playerName, e.text.text);
                ctx->nameLen += textLen;
            }
        }
    }

    // Movement Logic
    if (ctx->globalState == STATE_GAME) {
        Entity *p = &ctx->player;
        const Uint8 *k = SDL_GetKeyboardState(NULL);
        int busy = (p->state == DEAD || p->state == SHIELD);
        if (!busy) {
            p->vx = 0;
            p->vy = 0;
            if (k[SDL_SCANCODE_A]) {
                p->vx = -350;
                p->facing = -1;
            }
            if (k[SDL_SCANCODE_D]) {
                p->vx = 350;
                p->facing = 1;
            }
            if (k[SDL_SCANCODE_W])
                p->vy = -200;
            if (k[SDL_SCANCODE_S])
                p->vy = 200;
            if (p->z <= 0) {
                if (p->vx != 0 || p->vy != 0) {
                    if (p->state != ATTACK_LIGHT && p->state != ATTACK_HEAVY &&
                        p->state != ATTACK_SPECIAL && p->state != ATTACK_SPECIAL2 &&
                        p->state != DASH_ATTACK && p->state != HURT) {
                        p->state = RUN;
                    }
                } else {
                    if (p->state != ATTACK_LIGHT && p->state != ATTACK_HEAVY &&
                        p->state != ATTACK_SPECIAL && p->state != ATTACK_SPECIAL2 &&
                        p->state != DASH_ATTACK && p->state != HURT) {
                        p->state = IDLE;
                    }
                }
            }
        }
    }
}

int CheckCollision(double x, double y, Obstacle *obs, int count) {
    int pLeft = (int)x - 20;
    int pRight = (int)x + 20;
    int pTop = (int)y - 10;
    int pBot = (int)y + 10;

    for (int i = 0; i < count; i++) {
        int rLeft = (int)obs[i].x - (obs[i].w / 2);
        int rRight = (int)obs[i].x + (obs[i].w / 2);
        int rTop = (int)obs[i].y - obs[i].h;
        int rBot = (int)obs[i].y;

        if (pRight > rLeft && pLeft < rRight && pBot > rTop && pTop < rBot) {
            return 1;
        }
    }
    return 0;
}

void UpdateLogic(GameContext *ctx) {
    if (ctx->globalState != STATE_GAME)
        return;
    ctx->t2 = SDL_GetTicks();
    ctx->delta = (ctx->t2 - ctx->t1) * 0.001;
    if (ctx->delta > 0.05)
        ctx->delta = 0.05;
    ctx->t1 = ctx->t2;
    ctx->worldTime += ctx->delta;

    ctx->comboTimer += ctx->delta;
    if (ctx->comboTextTimer > 0)
        ctx->comboTextTimer -= ctx->delta;

    // Update Hit Streak Timer
    if (ctx->hitStreakTimer > 0) {
        ctx->hitStreakTimer -= ctx->delta;
    } else {
        ctx->hitStreak = 0; // Reset streak if too slow
    }

    Entity *p = &ctx->player;
    if (p->stateTimer > 0)
        p->stateTimer -= ctx->delta;
    else if (p->state == ATTACK_LIGHT || p->state == ATTACK_HEAVY || p->state == ATTACK_SPECIAL ||
             p->state == ATTACK_SPECIAL2 || p->state == DASH_ATTACK || p->state == HURT)
        p->state = IDLE;

    p->z += p->vz * ctx->delta;
    if (p->z > 0)
        p->vz -= GRAVITY * ctx->delta;
    else {
        p->z = 0;
        p->vz = 0;
    }

    // Dash Movement (Auto-Move fast)
    if (p->state == DASH_ATTACK) {
        p->vx = p->facing * 1000; // Super fast speed
    }

    // MOVEMENT LOGIC (With Rock Collision)
    double nextX = p->x + p->vx * ctx->delta;
    double nextY = p->y + p->vy * ctx->delta;

    if (nextX < 0)
        nextX = 0;
    if (nextX > ctx->stageWidth)
        nextX = ctx->stageWidth;
    if (nextY < FLOOR_MIN_Y)
        nextY = FLOOR_MIN_Y;
    if (nextY > FLOOR_MAX_Y)
        nextY = FLOOR_MAX_Y;

    if (!CheckCollision(nextX, p->y, ctx->obstacles, ctx->obstacleCount)) {
        p->x = nextX;
    }
    if (!CheckCollision(p->x, nextY, ctx->obstacles, ctx->obstacleCount)) {
        p->y = nextY;
    }

    //  DEATH TIMER
    if (p->hp <= 0 && p->state != DEAD) {
        p->state = DEAD;
        p->vx = 0;
        p->vy = 0;
        p->stateTimer = DEATH_DELAY;
    }

    ctx->cameraX = p->x - (ctx->logicalW / 2);
    if (ctx->cameraX < 0)
        ctx->cameraX = 0;
    if (ctx->cameraX > ctx->stageWidth - ctx->logicalW)
        ctx->cameraX = ctx->stageWidth - ctx->logicalW;

    // Update projectiles
    UpdateProjectiles(ctx);

    int activeEnemies = 0;
    if (ctx->enemies != NULL) {
        for (int i = 0; i < ctx->enemyCount; i++) {
            Entity *e = &ctx->enemies[i];
            if (!e->active)
                continue;
            activeEnemies++;

            if (e->stateTimer > 0)
                e->stateTimer -= ctx->delta;
            else if (e->state == ATTACK_LIGHT || e->state == ATTACK_SPECIAL || e->state == HURT)
                e->state = IDLE;

            if (e->enemyattackcooldown > 0)
                e->enemyattackcooldown -= ctx->delta;

            if (e->state == DEAD) {
                e->active = 0;
                continue;
            }
            if (e->hp <= 0) {
                e->state = DEAD;
                e->active = 0;
                ctx->score += 100;
                continue;
            }
            if (e->state == HURT || e->state == ATTACK_LIGHT)
                continue;
            if (e->state == ATTACK_SPECIAL && e->type != SMALL_DRAGON)
                continue;

            double dist = fabs(p->x - e->x);

            if (e->type == SMALL_DRAGON) {
                if (e->state != ATTACK_SPECIAL) {
                    e->facing = (p->x > e->x) ? 1 : -1;
                }

                static int dragonFireSpawned[100] = {0};
                static double dragonAttackCooldown[100] = {0};

                if (dragonAttackCooldown[i] > 0)
                    dragonAttackCooldown[i] -= ctx->delta;

                if (e->state == ATTACK_SPECIAL) {
                    if (e->stateTimer > 1.4 && !dragonFireSpawned[i]) {
                        SDL_Surface *fireAnim = (e->facing == 1) ? ctx->dFire_L : ctx->dFire_R;
                        int fW = fireAnim ? fireAnim->w / 9 : 50;
                        int fH = fireAnim ? fireAnim->h : 50;
                        SpawnProjectile(ctx, e->x + (e->facing * 40), e->y - 60, e->facing, fW, fH);
                        dragonFireSpawned[i] = 1;
                        dragonAttackCooldown[i] = 1.5;
                    }
                } else {
                    dragonFireSpawned[i] = 0;
                }

                if (e->state != ATTACK_SPECIAL) {
                    if (dist > 250) {
                        e->state = WALK;
                        e->x += (p->x > e->x ? 1 : -1) * 60 * ctx->delta;
                        e->y += (p->y > e->y ? 1 : -1) * 40 * ctx->delta;
                    } else if (dist < 250 && dist > 100 && dragonAttackCooldown[i] <= 0) {
                        e->state = ATTACK_SPECIAL;
                        e->stateTimer = 1.5;
                        e->vx = 0;
                    } else {
                        if (rand() % 100 < 2) {
                            e->state = ATTACK_LIGHT;
                            e->stateTimer = 0.4;
                        } else {
                            e->state = WALK;
                            e->x -= (p->x > e->x ? 1 : -1) * 50 * ctx->delta;
                        }
                    }
                }
            } else if (e->type == CHARGER) {
                e->facing = (p->x > e->x) ? 1 : -1;
                if (fabs(p->y - e->y) > 5) {
                    e->y += (p->y > e->y ? 1 : -1) * 100 * ctx->delta;
                }
                if (dist < 300 && dist > 35) {
                    e->state = RUN;
                    e->x += (p->x > e->x ? 1 : -1) * 200 * ctx->delta;
                } else if (dist <= 35) {
                    e->state = ATTACK_SPECIAL;
                    e->stateTimer = 1.2;
                } else if (fabs(p->y - e->y) > 20) {
                    e->state = WALK;
                } else {
                    e->state = IDLE;
                }
            } else if (e->type == DEMON) {
                double dy = (p->y + 75) - e->y;
                int aligned = (fabs(dy) < 10);
                e->facing = (p->x > e->x) ? 1 : -1;
                if (!aligned) {
                    e->state = WALK;
                    e->y += (dy > 0 ? 1 : -1) * 100 * ctx->delta;
                    if (dist < 200)
                        e->x -= (p->x > e->x ? 1 : -1) * 80 * ctx->delta;
                } else {
                    if (dist > 50) {
                        e->state = RUN;
                        e->x += (p->x > e->x ? 1 : -1) * 200 * ctx->delta;
                    } else {
                        if (e->enemyattackcooldown <= 0) {
                            e->state = ATTACK_SPECIAL;
                            e->stateTimer = 0.8;
                            e->enemyattackcooldown = 2.0;
                        } else {
                            e->state = IDLE;
                        }
                    }
                }
            } else if (e->type == CHASER) {
                if (dist > 50) {
                    e->state = WALK;
                    e->x += (p->x > e->x ? 1 : -1) * 100 * ctx->delta;
                    e->y += (p->y > e->y ? 1 : -1) * 50 * ctx->delta;
                } else {
                    e->state = ATTACK_LIGHT;
                    e->stateTimer = 0.5;
                }
            }

            if (e->y < ENEMY_MIN_Y)
                e->y = ENEMY_MIN_Y;
            if (e->y > FLOOR_MAX_Y)
                e->y = FLOOR_MAX_Y;
            if (e->x < 0)
                e->x = 0;
            if (e->x > ctx->stageWidth)
                e->x = ctx->stageWidth;

            //  PLAYER ATTACK LOGIC With Combo
            if ((p->state == ATTACK_LIGHT || p->state == ATTACK_HEAVY ||
                 p->state == ATTACK_SPECIAL || p->state == ATTACK_SPECIAL2 ||
                 p->state == DASH_ATTACK) &&
                p->stateTimer > 0.1) {

                double r = (p->state == ATTACK_LIGHT) ? 90 : 100;
                if (p->state == ATTACK_SPECIAL)
                    r = 120;
                if (p->state == ATTACK_SPECIAL2)
                    r = 130;
                if (p->state == DASH_ATTACK)
                    r = 100;

                double dx = e->x - p->x;
                int facingTarget = (dx * p->facing > 0);

                if (facingTarget && fabs(p->x - e->x) < r && fabs(p->z - e->z) < 150) {

                    // Check Vertical distance for DASH ATTACK
                    int validHit = 1;
                    if (p->state == DASH_ATTACK) {
                        if (fabs(p->y - e->y) > 30)
                            validHit = 0;
                    } else {
                        if (fabs(p->y - e->y) > 150)
                            validHit = 0;
                    }

                    if (validHit) {
                        int damage = 2;
                        if (p->state == ATTACK_HEAVY)
                            damage = 5;
                        if (p->state == ATTACK_SPECIAL)
                            damage = 10;
                        if (p->state == ATTACK_SPECIAL2)
                            damage = 10;
                        if (p->state == DASH_ATTACK)
                            damage = 8;

                        e->hp -= damage;
                        e->state = HURT;
                        e->stateTimer = 0.3;
                        e->x += (p->x < e->x ? 20 : -20);

                        //  Increase Hit Streak
                        ctx->hitStreak++;
                        ctx->hitStreakTimer = 3.0; // 3 seconds to keep streak alive

                        //  Score Multiplier
                        ctx->score += (10 * ctx->hitStreak);
                    }
                }
            }

            if (e->type != SMALL_DRAGON &&
                (e->state == ATTACK_LIGHT || e->state == ATTACK_SPECIAL) && e->stateTimer > 0.1) {
                double range = 60;
                if (e->type == CHARGER)
                    range = 35;
                if (e->type == DEMON)
                    range = 50;

                if (p->z < 30) {
                    if (fabs(e->x - p->x) < range && fabs(e->y - p->y) < 150) {
                        if (p->state != SHIELD && p->state != HURT && p->state != DEAD) {
                            p->hp -= 5;
                            p->state = HURT;
                            p->stateTimer = 0.3;
                            // Reset streak if player hit
                            ctx->hitStreak = 0;
                        }
                    }
                }
            }
        }
    }

    if (p->state == DEAD && p->stateTimer <= 0) {
        ctx->globalState = STATE_GAMEOVER;
    }
    if (p->x > ctx->stageWidth - 50 && activeEnemies == 0) {
        ctx->globalState = STATE_WIN;
    }
}

void DrawGame(GameContext *ctx) {
    // Sort items by Y (Depth)
    typedef struct {
        void *ptr;
        double y;
        int type; // 0 = Entity, 1 = Obstacle
    } RenderItem;

    RenderItem items[200];
    int count = 0;

    // 1. Add Enemies
    if (ctx->enemies) {
        for (int i = 0; i < ctx->enemyCount; i++) {
            if (ctx->enemies[i].active || ctx->enemies[i].state == DEAD) {
                items[count].ptr = &ctx->enemies[i];
                items[count].y = ctx->enemies[i].y;
                items[count].type = 0;
                count++;
            }
        }
    }

    // 2. Add Player
    items[count].ptr = &ctx->player;
    items[count].y = ctx->player.y;
    items[count].type = 0;
    count++;

    // 3. Add Rocks
    if (ctx->obstacles) {
        for (int i = 0; i < ctx->obstacleCount; i++) {
            items[count].ptr = &ctx->obstacles[i];
            items[count].y = ctx->obstacles[i].y;
            items[count].type = 1;
            count++;
        }
    }

    // 4. Bubble Sort
    for (int i = 0; i < count - 1; i++) {
        for (int j = 0; j < count - i - 1; j++) {
            if (items[j].y > items[j + 1].y) {
                RenderItem temp = items[j];
                items[j] = items[j + 1];
                items[j + 1] = temp;
            }
        }
    }

    SDL_FillRect(ctx->screen, NULL, ctx->black);

    // Draw Background
    if (!ctx->bgLayers[0].img) {
        SDL_Rect floorRect = {(int)(0 - ctx->cameraX), FLOOR_MIN_Y, ctx->stageWidth,
                              LOGICAL_HEIGHT - FLOOR_MIN_Y};
        SDL_FillRect(ctx->screen, &floorRect, ctx->darkGreen);
    } else {
        for (int i = 0; i < 8; i++) {
            if (ctx->bgLayers[i].img) {
                double startX = -ctx->cameraX * ctx->bgLayers[i].scrollSpeed;
                int imgW = ctx->bgLayers[i].img->w;
                int imgH = ctx->bgLayers[i].img->h;
                double relX = fmod(startX, imgW);
                if (relX > 0)
                    relX -= imgW;
                int drawY = LOGICAL_HEIGHT - imgH + ctx->bgLayers[i].yOffset;
                for (double x = relX; x < ctx->logicalW; x += imgW) {
                    SDL_Rect dst = {(int)x, drawY, imgW, imgH};
                    SDL_BlitSurface(ctx->bgLayers[i].img, NULL, ctx->screen, &dst);
                }
            }
        }
    }

    // 5. Draw All Items
    for (int i = 0; i < count; i++) {
        if (items[i].type == 0) {
            DrawEntity(ctx, (Entity *)items[i].ptr);
        } else {
            // Draw Rock
            Obstacle *obs = (Obstacle *)items[i].ptr;
            if (ctx->rockImg) {
                // Force size to be small (60px)
                int targetW = 60;
                int targetH = 60;
                if (ctx->rockImg->w > 0) {
                    targetH = (ctx->rockImg->h * targetW) / ctx->rockImg->w;
                }
                SDL_Rect dest;
                dest.w = targetW;
                dest.h = targetH;
                dest.x = (int)(obs->x - ctx->cameraX) - (dest.w / 2);
                dest.y = (int)(obs->y) - dest.h + 10;
                SDL_BlitScaled(ctx->rockImg, NULL, ctx->screen, &dest);
            }
        }
    }

    DrawProjectiles(ctx);

    SDL_Rect hpBg = {380, 20, 104, 12};
    SDL_FillRect(ctx->screen, &hpBg, ctx->black);
    int hpW = (int)((ctx->player.hp / 100.0) * 100);
    if (hpW < 0)
        hpW = 0;
    SDL_Rect hpFg = {382, 22, hpW, 8};
    SDL_FillRect(ctx->screen, &hpFg, ctx->green);

    char buf[64];
    snprintf(buf, 64, "SCORE: %d", ctx->score);
    DrawString(ctx->screen, 25, 20, buf, ctx->charset);
    snprintf(buf, 64, "TIME: %.1f", ctx->worldTime);
    DrawString(ctx->screen, 25, 35, buf, ctx->charset);

    // Draw Combo Visuals (Top Right)
    if (ctx->comboTextTimer > 0 && ctx->comboText) {
        int frames = 7;
        int frameW = ctx->comboText->w / frames;
        int frameH = ctx->comboText->h;
        int currentFrame = (int)(SDL_GetTicks() / 100) % frames;

        float scale = 2.5f;
        int scaledW = (int)(frameW * scale);
        int scaledH = (int)(frameH * scale);

        SDL_Rect src = {currentFrame * frameW, 0, frameW, frameH};
        SDL_Rect dst = {ctx->logicalW - scaledW - 10, 10, scaledW, scaledH};
        SDL_BlitScaled(ctx->comboText, &src, ctx->screen, &dst);
    }

    //  Draw HIT STREAK (HIT X #)
    if (ctx->hitStreak > 0) {
        float scale = 1.0f;
        int startX = ctx->logicalW - 100; // top-right
        int startY = 60;                  // Below COMBO text

        // 1. Draw "HIT"
        if (ctx->hitTextImg) {
            // Assume 10 frames of animation for HIT
            int hFrames = 10;
            int hW = ctx->hitTextImg->w / hFrames;
            int hH = ctx->hitTextImg->h;
            int curH = (int)(SDL_GetTicks() / 100) % hFrames;

            SDL_Rect src = {curH * hW, 0, hW, hH};
            SDL_Rect dst = {startX, startY, (int)(hW * scale), (int)(hH * scale)};
            SDL_BlitScaled(ctx->hitTextImg, &src, ctx->screen, &dst);

            //  Move Y down further for the next line
            startY += 60;
        }

        // Reset X to align the next line with HIT
        startX = ctx->logicalW - 100;

        // 2. Draw "X"
        if (ctx->xImg) {
            SDL_Rect dst = {startX, startY, (int)(ctx->xImg->w * scale),
                            (int)(ctx->xImg->h * scale)};
            SDL_BlitScaled(ctx->xImg, NULL, ctx->screen, &dst);
            startX += (int)(ctx->xImg->w * scale) + 5;
        }

        // 3. Draw Number (Streak)
        char numBuf[16];
        snprintf(numBuf, 16, "%d", ctx->hitStreak);
        for (int i = 0; i < (int)strlen(numBuf); i++) {
            int digit = numBuf[i] - '0';
            if (digit >= 0 && digit <= 9 && ctx->numImgs[digit]) {
                SDL_Rect dst = {startX, startY, (int)(ctx->numImgs[digit]->w * scale),
                                (int)(ctx->numImgs[digit]->h * scale)};
                SDL_BlitScaled(ctx->numImgs[digit], NULL, ctx->screen, &dst);
                startX += (int)(ctx->numImgs[digit]->w * scale) + 2;
            }
        }
    }

    // Developer Mode Display
    if (ctx->devMode) {
        char bufferStr[64] = "BUFFER: ";
        for (int i = 0; i < ctx->comboCount; i++) {
            if (ctx->comboBuffer[i] == 1)
                strcat(bufferStr, "Q ");
            else if (ctx->comboBuffer[i] == 2)
                strcat(bufferStr, "E ");
            else if (ctx->comboBuffer[i] == 3)
                strcat(bufferStr, "W ");
        }
        DrawString(ctx->screen, 10, 60, bufferStr, ctx->charset);

        char stateStr[64];
        const char *sName = "UNKNOWN";
        switch (ctx->player.state) {
        case IDLE:
            sName = "IDLE";
            break;
        case WALK:
            sName = "WALK";
            break;
        case RUN:
            sName = "RUN";
            break;
        case JUMP:
            sName = "JUMP";
            break;
        case ATTACK_LIGHT:
            sName = "LIGHT ATK";
            break;
        case ATTACK_HEAVY:
            sName = "HEAVY ATK";
            break;
        case ATTACK_SPECIAL:
            sName = "SPECIAL 1";
            break;
        case ATTACK_SPECIAL2:
            sName = "SPECIAL 2";
            break;
        case DASH_ATTACK:
            sName = "DASH ATK";
            break;
        case HURT:
            sName = "HURT";
            break;
        case DEAD:
            sName = "DEAD";
            break;
        case SHIELD:
            sName = "SHIELD";
            break;
        }
        snprintf(stateStr, 64, "STATE: %s", sName);
        DrawString(ctx->screen, 10, 70, stateStr, ctx->charset);
    }
}

int main(int argc, char *argv[]) {

    GameContext ctx = {0};
    if (SDL_Init(SDL_INIT_EVERYTHING) != 0) {
        printf("SDL Init Failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_DisplayMode dm;
    if (SDL_GetDesktopDisplayMode(0, &dm) != 0) {
        dm.w = 1920;
        dm.h = 1080;
    }
    float aspect = (float)dm.w / (float)dm.h;
    ctx.logicalH = LOGICAL_HEIGHT;
    ctx.logicalW = (int)(ctx.logicalH * aspect);

    ctx.window =
        SDL_CreateWindow("Samurai Beatemup", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 0, 0,
                         SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_ALLOW_HIGHDPI);

    ctx.renderer = SDL_CreateRenderer(ctx.window, -1, SDL_RENDERER_ACCELERATED);
    SDL_RenderSetLogicalSize(ctx.renderer, ctx.logicalW, ctx.logicalH);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");

    ctx.screen = SDL_CreateRGBSurface(0, ctx.logicalW, ctx.logicalH, 32, 0x00FF0000, 0x0000FF00,
                                      0x000000FF, 0xFF000000);
    ctx.scrtex = SDL_CreateTexture(ctx.renderer, SDL_PIXELFORMAT_ARGB8888,
                                   SDL_TEXTUREACCESS_STREAMING, ctx.logicalW, ctx.logicalH);

    ctx.charset = SDL_LoadBMP("./images/cs8x8.bmp");
    if (ctx.charset)
        AutoColorKey(ctx.charset);

    // Load Menu Background
    ctx.menuBg = SDL_LoadBMP("./images/menu.bmp");
    ctx.highscoresBg = SDL_LoadBMP("./images/highscores.bmp");

    const char *bgNames[] = {"sky.bmp",  "back_trees.bmp", "crypt.bmp", "graves.bmp",
                             "wall.bmp", "ground.bmp",     "bones.bmp", "tree.bmp"};
    double speeds[8] = {0.1, 0.2, 0.3, 0.4, 0.6, 1.0, 1.0, 1.2};
    int yOffsets[8] = {0, 0, 0, 0, 0, 0, 0, 0};

    char bgPath[128];
    float globalScale = 1.0f;
    char text[30];

    for (int i = 0; i < 8; i++) {
        snprintf(bgPath, sizeof(bgPath), "./images/background/%s", bgNames[i]);
        SDL_Surface *rawImg = SDL_LoadBMP(bgPath);
        if (!rawImg) {
            printf("Warning: BG %s not found at %s\n", bgNames[i], bgPath);
            ctx.bgLayers[i].img = NULL;
        } else {
            if (i == 0) {
                globalScale = (float)LOGICAL_HEIGHT / (float)rawImg->h;
                ctx.bgLayers[i].img = ScaleSurface(rawImg, globalScale);
            } else {
                ctx.bgLayers[i].img = ScaleSurface(rawImg, globalScale);
            }
            ctx.bgLayers[i].scrollSpeed = speeds[i];
            ctx.bgLayers[i].yOffset = yOffsets[i];
        }
    }

    // Player
    ctx.pIdle_R = SDL_LoadBMP("./images/samurai/Idle.bmp");
    AutoColorKey(ctx.pIdle_R);
    ctx.pRun_R = SDL_LoadBMP("./images/samurai/Run.bmp");
    AutoColorKey(ctx.pRun_R);
    ctx.pJump_R = SDL_LoadBMP("./images/samurai/Jump.bmp");
    AutoColorKey(ctx.pJump_R);
    ctx.pAtk1_R = SDL_LoadBMP("./images/samurai/Attack_1.bmp");
    AutoColorKey(ctx.pAtk1_R);
    ctx.pAtk2_R = SDL_LoadBMP("./images/samurai/Attack_2.bmp");
    AutoColorKey(ctx.pAtk2_R);

    // Special Attack 1
    ctx.pAtk3_R = SDL_LoadBMP("./images/samurai/Attack_3.bmp");
    AutoColorKey(ctx.pAtk3_R);

    // Special Attack 2
    ctx.pAtk4_R = SDL_LoadBMP("./images/samurai/Attack_4.bmp");
    AutoColorKey(ctx.pAtk4_R);

    ctx.pShield_R = SDL_LoadBMP("./images/samurai/Shield.bmp");
    AutoColorKey(ctx.pShield_R);

    ctx.pIdle_L = FlipSurface(ctx.pIdle_R);
    ctx.pRun_L = FlipSurface(ctx.pRun_R);
    ctx.pJump_L = FlipSurface(ctx.pJump_R);
    ctx.pAtk1_L = FlipSurface(ctx.pAtk1_R);
    ctx.pAtk2_L = FlipSurface(ctx.pAtk2_R);

    // Flip Specials using FlipAnim (Frames, not Surface)
    ctx.pAtk3_L = FlipAnim(ctx.pAtk3_R, 3); // 3 frames
    ctx.pAtk4_L = FlipAnim(ctx.pAtk4_R, 4); // 4 frames

    ctx.pShield_L = FlipSurface(ctx.pShield_R);

    // PLAYER DEAD/HURT
    ctx.pHurt_R = SDL_LoadBMP("./images/samurai/Hurt.bmp");
    AutoColorKey(ctx.pHurt_R);
    ctx.pDead_R = SDL_LoadBMP("./images/samurai/Dead.bmp");
    AutoColorKey(ctx.pDead_R);
    ctx.pHurt_L = FlipSurface(ctx.pHurt_R);
    ctx.pDead_L = FlipSurface(ctx.pDead_R);

    // Load Obstacle (Rock)
    ctx.rockImg = SDL_LoadBMP("./images/rock.bmp");
    if (ctx.rockImg)
        AutoColorKey(ctx.rockImg);

    // Load Combo Visuals
    ctx.comboText = SDL_LoadBMP("./images/combo.bmp");
    if (ctx.comboText)
        AutoColorKey(ctx.comboText);

    //  Load HIT
    ctx.hitTextImg = SDL_LoadBMP("./images/hit/hit.bmp");
    if (ctx.hitTextImg)
        AutoColorKey(ctx.hitTextImg);
    ctx.xImg = SDL_LoadBMP("./images/hit/x.bmp");
    if (ctx.xImg)
        AutoColorKey(ctx.xImg);

    for (int i = 0; i < 10; i++) {
        char buf[64];
        snprintf(buf, 64, "./images/hit/%d.bmp", i);
        ctx.numImgs[i] = SDL_LoadBMP(buf);
        if (ctx.numImgs[i])
            AutoColorKey(ctx.numImgs[i]);
    }

    // Dragon
    ctx.dIdle_L = LoadStitchedAnim("./images/small_dragon/Idle", 3);
    ctx.dWalk_L = LoadStitchedAnim("./images/small_dragon/Walk", 4);
    ctx.dAtk_L = LoadStitchedAnim("./images/small_dragon/Attack", 3);
    ctx.dFire_L = LoadStitchedAnim("./images/small_dragon/Fire_Attack", 9);
    ctx.dHurt_L = LoadStitchedAnim("./images/small_dragon/Hurt", 2);
    ctx.dDead_L = LoadStitchedAnim("./images/small_dragon/Death", 4);

    if (!ctx.dFire_L)
        ctx.dFire_L = ctx.dAtk_L;
    ctx.dIdle_R = FlipAnim(ctx.dIdle_L, 3);
    ctx.dWalk_R = FlipAnim(ctx.dWalk_L, 4);
    ctx.dAtk_R = FlipAnim(ctx.dAtk_L, 3);
    ctx.dFire_R = FlipAnim(ctx.dFire_L, 9);
    ctx.dHurt_R = FlipAnim(ctx.dHurt_L, 2);
    ctx.dDead_R = FlipAnim(ctx.dDead_L, 4);

    // Lizard
    ctx.lIdle_L = LoadStitchedAnim("./images/lizard/Idle", 3);
    ctx.lWalk_L = LoadStitchedAnim("./images/lizard/Walk", 6);
    ctx.lAtk_L = LoadStitchedAnim("./images/lizard/Attack", 5);
    ctx.lHurt_L = LoadStitchedAnim("./images/lizard/Hurt", 2);
    ctx.lDead_L = LoadStitchedAnim("./images/lizard/Death", 6);
    ctx.lIdle_R = FlipAnim(ctx.lIdle_L, 3);
    ctx.lWalk_R = FlipAnim(ctx.lWalk_L, 6);
    ctx.lAtk_R = FlipAnim(ctx.lAtk_L, 5);
    ctx.lHurt_R = FlipAnim(ctx.lHurt_L, 2);
    ctx.lDead_R = FlipAnim(ctx.lDead_L, 6);

    // Demon
    ctx.dmIdle_L = LoadStitchedAnim("./images/demon/Idle", 3);
    ctx.dmWalk_L = LoadStitchedAnim("./images/demon/Walk", 6);
    ctx.dmAtk_L = LoadStitchedAnim("./images/demon/Attack", 5);
    ctx.dmHurt_L = LoadStitchedAnim("./images/demon/Hurt", 2);
    ctx.dmDead_L = LoadStitchedAnim("./images/demon/Death", 6);
    ctx.dmIdle_R = FlipAnim(ctx.dmIdle_L, 3);
    ctx.dmWalk_R = FlipAnim(ctx.dmWalk_L, 6);
    ctx.dmAtk_R = FlipAnim(ctx.dmAtk_L, 5);
    ctx.dmHurt_R = FlipAnim(ctx.dmHurt_L, 2);
    ctx.dmDead_R = FlipAnim(ctx.dmDead_L, 6);

    ctx.black = 0x000000;
    ctx.green = 0x005500;
    ctx.darkGreen = 0x003300;
    ctx.red = 0xAA0000;
    ctx.blue = 0x0000AA;
    ctx.white = 0xFFFFFF;
    ctx.yellow = 0xFFFF00;

    ctx.globalState = STATE_MENU;
    ctx.t1 = SDL_GetTicks();

    // Initialize projectiles
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        ctx.projectiles[i].active = 0;
    }

    while (!ctx.quit) {
        HandleInput(&ctx);

        if (ctx.globalState == STATE_GAME) {
            UpdateLogic(&ctx);
            DrawGame(&ctx);
            DrawString(ctx.screen, 100, 100, "A,B,C,D,E,F,G,H,I", ctx.charset);
        } else if (ctx.globalState == STATE_WIN || ctx.globalState == STATE_GAMEOVER) {
            // Transition to name input
            ctx.globalState = STATE_NAME_INPUT;
            ctx.playerName[0] = '\0';
            ctx.nameLen = 0;
            SDL_StartTextInput();
        } else if (ctx.globalState == STATE_NAME_INPUT) {
            SDL_FillRect(ctx.screen, NULL, ctx.black);
            DrawString(ctx.screen, 200, 200, "GAME OVER - ENTER NAME:", ctx.charset);
            DrawString(ctx.screen, 200, 230, ctx.playerName, ctx.charset);

        } else if (ctx.globalState == STATE_HIGHSCORES) {
            DrawHighScores(&ctx);
        } else {
            // Draw custom menu background
            if (ctx.menuBg) {
                SDL_Rect destRect = {0, 0, ctx.logicalW, ctx.logicalH};
                SDL_BlitScaled(ctx.menuBg, NULL, ctx.screen, &destRect);
            } else {
                SDL_FillRect(ctx.screen, NULL, ctx.black);
            }
        }

        SDL_UpdateTexture(ctx.scrtex, NULL, ctx.screen->pixels, ctx.screen->pitch);
        SDL_RenderCopy(ctx.renderer, ctx.scrtex, NULL, NULL);
        SDL_RenderPresent(ctx.renderer);
    }

    if (ctx.enemies)
        free(ctx.enemies);
    if (ctx.menuBg)
        SDL_FreeSurface(ctx.menuBg);
    SDL_Quit();
    return 0;
}