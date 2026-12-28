#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The game is drawn on a surface of this height, then scaled to the window
#define LOGICAL_HEIGHT 480

#define GRAVITY 1900.0

// Walkable area: top edge for the player, for enemies, and the shared bottom edge
#define FLOOR_MIN_Y 230
#define ENEMY_MIN_Y 340
#define FLOOR_MAX_Y 470

// Seconds between the player dying and the name screen
#define DEATH_DELAY 10.0

#define MAX_PROJECTILES 20
#define MAX_STAGE_OBJECTS 200
#define MAX_SCORES 100
#define BG_LAYERS 8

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
    int fireSpawned; // dragon: fireball already released in this attack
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
} ParallaxLayer;

typedef struct {
    // Name entry
    char playerName[32];
    int nameLen;
    int keyRepeat; // last key press was an auto-repeat of a held key
    int won;       // the last game ended with a win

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

    ParallaxLayer bgLayers[BG_LAYERS];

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

    // Dragon
    SDL_Surface *dIdle_R, *dIdle_L, *dWalk_R, *dWalk_L, *dAtk_R, *dAtk_L;
    SDL_Surface *dFire_R, *dFire_L, *dHurt_R, *dHurt_L, *dDead_R, *dDead_L;

    // Lizard
    SDL_Surface *lIdle_R, *lIdle_L, *lWalk_R, *lWalk_L, *lAtk_R, *lAtk_L;
    SDL_Surface *lHurt_R, *lHurt_L, *lDead_R, *lDead_L;

    // Demon
    SDL_Surface *dmIdle_R, *dmIdle_L, *dmWalk_R, *dmWalk_L, *dmAtk_R, *dmAtk_L;
    SDL_Surface *dmHurt_R, *dmHurt_L, *dmDead_R, *dmDead_L;

    // Projectiles
    Projectile projectiles[MAX_PROJECTILES];

    Uint32 t1, t2;
    double delta, worldTime;
    int quit;
    GameState globalState;
    Entity player;
    Entity *enemies;
    int enemyCount;
    int score;
    double cameraX;
    int stageWidth;
    Uint32 black, green, darkGreen, red, blue;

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

int IsAttacking(EntityState state) {
    return state == ATTACK_LIGHT || state == ATTACK_HEAVY || state == ATTACK_SPECIAL ||
           state == ATTACK_SPECIAL2 || state == DASH_ATTACK;
}

// The font image is a 16x16 grid of 8x8 characters in ASCII order.
// Each character gets a black shadow so it stays readable on any background.
void DrawStringScaled(SDL_Surface *screen, int x, int y, const char *text, SDL_Surface *charset,
                      int scale) {
    while (*text) {
        int c = *text & 255;
        SDL_Rect s = {(c % 16) * 8, (c / 16) * 8, 8, 8};
        SDL_Rect shadow = {x + scale, y + scale, 8 * scale, 8 * scale};
        SDL_Rect d = {x, y, 8 * scale, 8 * scale};
        SDL_SetSurfaceColorMod(charset, 0, 0, 0);
        SDL_BlitScaled(charset, &s, screen, &shadow);
        SDL_SetSurfaceColorMod(charset, 255, 255, 255);
        SDL_BlitScaled(charset, &s, screen, &d);
        x += 8 * scale;
        text++;
    }
}

void DrawString(SDL_Surface *screen, int x, int y, const char *text, SDL_Surface *charset) {
    DrawStringScaled(screen, x, y, text, charset, 1);
}

void DrawStringCentered(GameContext *ctx, int y, const char *text, int scale) {
    int width = (int)strlen(text) * 8 * scale;
    DrawStringScaled(ctx->screen, (ctx->logicalW - width) / 2, y, text, ctx->charset, scale);
}

void DrawBox(SDL_Surface *screen, int x, int y, int w, int h, Uint32 fill) {
    SDL_Rect r = {x, y, w, h};
    SDL_FillRect(screen, &r, fill);
}

// Loads images/<relPath>, or images/placeholder/<relPath> if the first file is missing.
// The result always has 4 bytes per pixel, so pixels can be accessed as Uint32.
SDL_Surface *LoadImage(const char *relPath) {
    char path[256];
    snprintf(path, sizeof(path), "images/%s", relPath);
    SDL_Surface *raw = SDL_LoadBMP(path);
    if (!raw) {
        snprintf(path, sizeof(path), "images/placeholder/%s", relPath);
        raw = SDL_LoadBMP(path);
    }
    if (!raw)
        return NULL;
    SDL_Surface *converted = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(raw);
    return converted;
}

// Makes the color of the top-left pixel transparent
void AutoColorKey(SDL_Surface *s) {
    if (!s)
        return;
    if (SDL_LockSurface(s) < 0)
        return;
    Uint32 keyColor = *(Uint32 *)s->pixels;
    SDL_UnlockSurface(s);
    SDL_SetColorKey(s, SDL_TRUE, keyColor);
}

SDL_Surface *LoadSprite(const char *relPath) {
    SDL_Surface *s = LoadImage(relPath);
    AutoColorKey(s);
    return s;
}

// Returns a scaled copy and frees the source
SDL_Surface *ScaleSurface(SDL_Surface *src, float ratio) {
    if (!src)
        return NULL;
    int newW = (int)(src->w * ratio);
    int newH = (int)(src->h * ratio);
    SDL_Surface *dest =
        SDL_CreateRGBSurface(0, newW, newH, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
    if (!dest) {
        SDL_FreeSurface(src);
        return NULL;
    }
    SDL_Rect destRect = {0, 0, newW, newH};
    SDL_BlitScaled(src, NULL, dest, &destRect);
    SDL_FreeSurface(src);
    return dest;
}

// Mirrors every frame of a sprite sheet but keeps the frames in the same order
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
    // A row can be longer in memory than the visible width, so step by pitch
    int srcRow = sfc->pitch / 4;
    int dstRow = result->pitch / 4;

    for (int f = 0; f < frames; f++) {
        int offset = f * frameW;
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < frameW; x++) {
                int srcIdx = y * srcRow + offset + x;
                int dstIdx = y * dstRow + offset + (frameW - 1 - x);
                dstPixels[dstIdx] = srcPixels[srcIdx];
            }
        }
    }

    SDL_UnlockSurface(sfc);
    SDL_UnlockSurface(result);
    AutoColorKey(result);
    return result;
}

// Joins <basePath>1.bmp, <basePath>2.bmp, ... into one sprite sheet
SDL_Surface *LoadStitchedAnim(const char *basePath, int frames) {
    char path[256];
    SDL_Surface *stitched = NULL;
    int w = 0, h = 0;
    for (int i = 1; i <= frames; i++) {
        snprintf(path, 256, "%s%d.bmp", basePath, i);
        SDL_Surface *tmp = LoadSprite(path);
        if (!tmp)
            continue;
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

// HIGH SCORE SYSTEM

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

// Reads one "name score" line. The score is after the last space, so names may contain spaces.
int ParseScoreLine(const char *line, HighScore *out) {
    const char *lastSpace = strrchr(line, ' ');
    if (!lastSpace || lastSpace == line)
        return 0;
    if (sscanf(lastSpace, "%d", &out->score) != 1)
        return 0;
    snprintf(out->name, sizeof(out->name), "%.*s", (int)(lastSpace - line), line);
    return 1;
}

void DrawHighScores(GameContext *ctx) {
    if (ctx->highscoresBg) {
        SDL_Rect destRect = {0, 0, ctx->logicalW, ctx->logicalH};
        SDL_BlitScaled(ctx->highscoresBg, NULL, ctx->screen, &destRect);
    } else {
        SDL_FillRect(ctx->screen, NULL, 0x1a1a2e);
        DrawStringCentered(ctx, 60, "HIGH SCORES", 5);
    }
    DrawStringCentered(ctx, 420, "PRESS ESC TO RETURN", 1);

    FILE *f = fopen("scores.txt", "r");
    if (!f) {
        DrawStringCentered(ctx, 200, "NO SCORES YET", 2);
        return;
    }

    HighScore scores[MAX_SCORES];
    int count = 0;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        if (count == MAX_SCORES) {
            // Array full: drop the lowest score to make room
            qsort(scores, count, sizeof(HighScore), compareScores);
            count--;
        }
        if (ParseScoreLine(line, &scores[count]))
            count++;
    }
    fclose(f);

    qsort(scores, count, sizeof(HighScore), compareScores);

    int y = 150;
    char buf[64];
    for (int i = 0; i < count && i < 10; i++) {
        snprintf(buf, 64, "%d. %.31s  %d", i + 1, scores[i].name, scores[i].score);
        DrawStringCentered(ctx, y, buf, 2);
        y += 25;
    }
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
        SDL_Surface *fireAnim = (proj->facing == 1) ? ctx->dFire_R : ctx->dFire_L;

        if (!fireAnim) {
            DrawBox(ctx->screen, (int)(proj->x - ctx->cameraX) - 10, (int)proj->y - 30, 20, 10,
                    ctx->red);
        } else {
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

void FreeStage(GameContext *ctx) {
    free(ctx->obstacles);
    free(ctx->enemies);
    ctx->obstacles = NULL;
    ctx->enemies = NULL;
    ctx->obstacleCount = 0;
    ctx->enemyCount = 0;
}

// Stage format is described in STAGE_FORMAT.md. Returns 0 if the file is missing or invalid.
int load_stage(GameContext *ctx, const char *filename) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        printf("Cannot open %s\n", filename);
        return 0;
    }

    int totalObjects;
    // Read Width and Total Object Count (Enemies + Rocks)
    if (fscanf(file, "%d %d", &ctx->stageWidth, &totalObjects) != 2 || ctx->stageWidth <= 0 ||
        totalObjects < 0 || totalObjects > MAX_STAGE_OBJECTS) {
        printf("%s: invalid first line\n", filename);
        fclose(file);
        return 0;
    }

    // Count Rocks (Type 0) vs Enemies
    int countRocks = 0;
    int countEnemies = 0;
    int type, sx, sy;
    long dataStartPos = ftell(file);

    for (int i = 0; i < totalObjects; i++) {
        if (fscanf(file, "%d %d %d", &type, &sx, &sy) != 3) {
            printf("%s: expected %d objects, found %d\n", filename, totalObjects, i);
            totalObjects = i;
            break;
        }
        if (type == 0)
            countRocks++;
        else
            countEnemies++;
    }

    // Allocate Memory
    FreeStage(ctx);
    ctx->obstacles = (Obstacle *)malloc(countRocks * sizeof(Obstacle));
    ctx->enemies = (Entity *)malloc(countEnemies * sizeof(Entity));
    if ((countRocks > 0 && !ctx->obstacles) || (countEnemies > 0 && !ctx->enemies)) {
        fclose(file);
        return 0;
    }
    ctx->obstacleCount = countRocks;
    ctx->enemyCount = countEnemies;

    // Second pass: load the objects
    fseek(file, dataStartPos, SEEK_SET);

    int eIdx = 0;
    int rIdx = 0;

    for (int i = 0; i < totalObjects; i++) {
        if (fscanf(file, "%d %d %d", &type, &sx, &sy) != 3)
            break;

        if (type == 0) {
            // LOAD ROCK
            ctx->obstacles[rIdx].x = (double)sx;
            ctx->obstacles[rIdx].y = (double)sy;
            ctx->obstacles[rIdx].w = 60; // Collision box, lower than the image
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
            e->fireSpawned = 0;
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
        // No usable stage: play an empty one
        FreeStage(ctx);
        ctx->stageWidth = 3000;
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
    ctx->player.stateTimer = 0;
    ctx->t1 = SDL_GetTicks();

    // Reset combo and streak
    ctx->comboCount = 0;
    ctx->comboTimer = 0;
    ctx->comboTextTimer = 0;
    ctx->devMode = 0;
    ctx->hitStreak = 0;
    ctx->hitStreakTimer = 0;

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
            currentAnim = useRight ? ctx->dmDead_R : ctx->dmDead_L;
            frames = 6;
            speed = 150;
            loop = 0;
        } else if (e->state == HURT) {
            currentAnim = useRight ? ctx->dmHurt_R : ctx->dmHurt_L;
            frames = 2;
            speed = 150;
        } else if (e->state == ATTACK_SPECIAL || e->state == ATTACK_LIGHT) {
            currentAnim = useRight ? ctx->dmAtk_R : ctx->dmAtk_L;
            frames = 4;
            speed = 100;
            loop = 0;
        } else if (fabs(e->vx) > 10 || fabs(e->vy) > 10 || e->state == WALK || e->state == RUN) {
            currentAnim = useRight ? ctx->dmWalk_R : ctx->dmWalk_L;
            frames = 6;
            speed = 120;
        } else {
            currentAnim = useRight ? ctx->dmIdle_R : ctx->dmIdle_L;
            frames = 3;
            speed = 200;
        }
        if (!currentAnim) {
            currentAnim = useRight ? ctx->dmIdle_R : ctx->dmIdle_L;
            frames = 3;
        }
    } else if (e->type == SMALL_DRAGON) {
        int useRight = (e->facing == 1);
        if (e->state == DEAD) {
            currentAnim = useRight ? ctx->dDead_R : ctx->dDead_L;
            frames = 4;
            speed = 200;
            loop = 0;
        } else if (e->state == HURT) {
            currentAnim = useRight ? ctx->dHurt_R : ctx->dHurt_L;
            frames = 2;
            speed = 150;
        } else if (e->state == ATTACK_LIGHT) {
            currentAnim = useRight ? ctx->dAtk_R : ctx->dAtk_L;
            frames = 3;
            speed = 100;
            loop = 0;
        } else if (e->state == ATTACK_SPECIAL) {
            currentAnim = useRight ? ctx->dAtk_R : ctx->dAtk_L;
            frames = 3;
            speed = 100;
            loop = 1;
        } else if (fabs(e->vx) > 10 || fabs(e->vy) > 10 || e->state == WALK) {
            currentAnim = useRight ? ctx->dWalk_R : ctx->dWalk_L;
            frames = 4;
            speed = 150;
        } else {
            currentAnim = useRight ? ctx->dIdle_R : ctx->dIdle_L;
            frames = 3;
            speed = 200;
        }
        if (!currentAnim) {
            currentAnim = useRight ? ctx->dIdle_R : ctx->dIdle_L;
            frames = 3;
        }
    } else if (e->type == CHARGER) {
        int useRight = (e->facing == 1);
        if (e->state == DEAD) {
            currentAnim = useRight ? ctx->lDead_R : ctx->lDead_L;
            frames = 6;
            speed = 150;
            loop = 0;
        } else if (e->state == HURT) {
            currentAnim = useRight ? ctx->lHurt_R : ctx->lHurt_L;
            frames = 2;
            speed = 150;
        } else if (e->state == ATTACK_SPECIAL || e->state == ATTACK_LIGHT) {
            currentAnim = useRight ? ctx->lAtk_R : ctx->lAtk_L;
            frames = 5;
            speed = 80;
            loop = 0;
        } else if (fabs(e->vx) > 10 || fabs(e->vy) > 10 || e->state == RUN || e->state == WALK) {
            currentAnim = useRight ? ctx->lWalk_R : ctx->lWalk_L;
            frames = 6;
            speed = 120;
        } else {
            currentAnim = useRight ? ctx->lIdle_R : ctx->lIdle_L;
            frames = 3;
            speed = 200;
        }
        if (!currentAnim) {
            currentAnim = useRight ? ctx->lIdle_R : ctx->lIdle_L;
            frames = 3;
        }
    } else {
        // The player and CHASER enemies share the samurai sprites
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
            currentAnim = useRight ? ctx->pRun_R : ctx->pRun_L; // Same sheet as running
            frames = 8;
            speed = 30;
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
                } else {
                    currentFrame = frames - 1;
                }
            } else if (IsAttacking(e->state)) {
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
            } else if (e->z > 0) {
                // Jump frame depends on vertical speed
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

// Remembers the last 10 keys (1 = Q, 2 = E, 3 = W). A pause over 1 second clears them.
void AddComboInput(GameContext *ctx, int inputType) {
    if (ctx->comboTimer > 1.0) {
        ctx->comboCount = 0;
    }
    if (ctx->comboCount < 10) {
        ctx->comboBuffer[ctx->comboCount++] = inputType;
    } else {
        for (int i = 0; i < 9; i++)
            ctx->comboBuffer[i] = ctx->comboBuffer[i + 1];
        ctx->comboBuffer[9] = inputType;
    }
    ctx->comboTimer = 0.0;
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
            ctx->keyRepeat = e.key.repeat;

            if (e.key.keysym.sym == SDLK_ESCAPE) {
                if (ctx->globalState == STATE_GAME)
                    ctx->quit = 1;
                else if (ctx->globalState == STATE_MENU)
                    ctx->quit = 1;
                else {
                    if (ctx->globalState == STATE_NAME_INPUT)
                        SDL_StopTextInput();
                    ctx->globalState = STATE_MENU;
                }
            } else if (ctx->globalState == STATE_NAME_INPUT) {
                if (e.key.keysym.sym == SDLK_BACKSPACE && ctx->nameLen > 0) {
                    ctx->playerName[--ctx->nameLen] = '\0';
                }
                if (e.key.keysym.sym == SDLK_RETURN && ctx->nameLen > 0) {
                    SaveScore(ctx->playerName, ctx->score);
                    SDL_StopTextInput();
                    ctx->globalState = STATE_HIGHSCORES;
                }
            } else if (ctx->globalState == STATE_MENU) {
                if (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_n) {
                    ResetGame(ctx);
                    ctx->globalState = STATE_GAME;
                }
                if (e.key.keysym.sym == SDLK_h) {
                    ctx->globalState = STATE_HIGHSCORES;
                }
            } else if (ctx->globalState == STATE_GAME) {
                // Toggle Developer Mode
                if (e.key.keysym.sym == SDLK_p && !e.key.repeat)
                    ctx->devMode = !ctx->devMode;

                // W is also part of a combo
                if (e.key.keysym.sym == SDLK_w && !e.key.repeat)
                    AddComboInput(ctx, 3);

                if (e.key.keysym.sym == SDLK_n) {
                    ResetGame(ctx);
                }

                Entity *p = &ctx->player;
                // Attacks cannot be interrupted
                if (p->state != DEAD && p->state != HURT && !IsAttacking(p->state)) {

                    // Q KEY (Light Attack)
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

                    // E KEY (Heavy Attack)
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
            // Skip repeats, so a key held since the fight does not fill in the name
            if (ctx->keyRepeat)
                continue;
            for (const char *c = e.text.text; *c; c++) {
                // The font only covers plain ASCII
                if (*c >= 32 && *c < 127 && ctx->nameLen < (int)sizeof(ctx->playerName) - 1) {
                    ctx->playerName[ctx->nameLen++] = *c;
                    ctx->playerName[ctx->nameLen] = '\0';
                }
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
            if (p->z <= 0 && !IsAttacking(p->state) && p->state != HURT) {
                p->state = (p->vx != 0 || p->vy != 0) ? RUN : IDLE;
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
    else if (IsAttacking(p->state) || p->state == HURT)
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
        p->vx = p->facing * 1000;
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

    // If the player starts inside a rock, let them walk out of it
    int stuck = CheckCollision(p->x, p->y, ctx->obstacles, ctx->obstacleCount);
    if (stuck || !CheckCollision(nextX, p->y, ctx->obstacles, ctx->obstacleCount)) {
        p->x = nextX;
    }
    if (stuck || !CheckCollision(p->x, nextY, ctx->obstacles, ctx->obstacleCount)) {
        p->y = nextY;
    }

    // DEATH TIMER
    if (p->hp <= 0 && p->state != DEAD) {
        p->state = DEAD;
        p->vx = 0;
        p->vy = 0;
        p->stateTimer = DEATH_DELAY;
    }

    ctx->cameraX = p->x - (ctx->logicalW / 2);
    if (ctx->cameraX > ctx->stageWidth - ctx->logicalW)
        ctx->cameraX = ctx->stageWidth - ctx->logicalW;
    if (ctx->cameraX < 0)
        ctx->cameraX = 0;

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

                if (e->state == ATTACK_SPECIAL) {
                    if (e->stateTimer > 1.4 && !e->fireSpawned) {
                        SDL_Surface *fireAnim = (e->facing == 1) ? ctx->dFire_R : ctx->dFire_L;
                        int fW = fireAnim ? fireAnim->w / 9 : 50;
                        int fH = fireAnim ? fireAnim->h : 50;
                        SpawnProjectile(ctx, e->x + (e->facing * 40), e->y - 60, e->facing, fW, fH);
                        e->fireSpawned = 1;
                        e->enemyattackcooldown = 1.5;
                    }
                } else {
                    e->fireSpawned = 0;
                }

                if (e->state != ATTACK_SPECIAL) {
                    if (dist > 250) {
                        e->state = WALK;
                        e->x += (p->x > e->x ? 1 : -1) * 60 * ctx->delta;
                        e->y += (p->y > e->y ? 1 : -1) * 40 * ctx->delta;
                    } else if (dist < 250 && dist > 100 && e->enemyattackcooldown <= 0) {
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
                e->facing = (p->x > e->x) ? 1 : -1;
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

            // Player hits enemy
            if (IsAttacking(p->state) && p->stateTimer > 0.1) {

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

                        // Increase Hit Streak
                        ctx->hitStreak++;
                        ctx->hitStreakTimer = 3.0; // 3 seconds to keep streak alive

                        // Score Multiplier
                        ctx->score += (10 * ctx->hitStreak);
                    }
                }
            }

            // Enemy hits player (dragons only hurt with fireballs)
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
    } else if (p->hp > 0 && p->x > ctx->stageWidth - 50 && activeEnemies == 0) {
        ctx->globalState = STATE_WIN;
    }
}

void DrawBackground(GameContext *ctx) {
    SDL_FillRect(ctx->screen, NULL, ctx->black);
    if (!ctx->bgLayers[0].img) {
        SDL_Rect floorRect = {(int)(0 - ctx->cameraX), FLOOR_MIN_Y, ctx->stageWidth,
                              ctx->logicalH - FLOOR_MIN_Y};
        SDL_FillRect(ctx->screen, &floorRect, ctx->darkGreen);
    } else {
        for (int i = 0; i < BG_LAYERS; i++) {
            if (ctx->bgLayers[i].img) {
                double startX = -ctx->cameraX * ctx->bgLayers[i].scrollSpeed;
                int imgW = ctx->bgLayers[i].img->w;
                int imgH = ctx->bgLayers[i].img->h;
                double relX = fmod(startX, imgW);
                if (relX > 0)
                    relX -= imgW;
                int drawY = ctx->logicalH - imgH;
                for (double x = relX; x < ctx->logicalW; x += imgW) {
                    SDL_Rect dst = {(int)x, drawY, imgW, imgH};
                    SDL_BlitSurface(ctx->bgLayers[i].img, NULL, ctx->screen, &dst);
                }
            }
        }
    }
}

void DrawMenu(GameContext *ctx) {
    if (ctx->menuBg) {
        SDL_Rect destRect = {0, 0, ctx->logicalW, ctx->logicalH};
        SDL_BlitScaled(ctx->menuBg, NULL, ctx->screen, &destRect);
        return;
    }
    DrawBackground(ctx);
    DrawBox(ctx->screen, ctx->logicalW / 2 - 260, 120, 520, 230, ctx->black);
    DrawStringCentered(ctx, 150, "SAMURAI", 6);
    DrawStringCentered(ctx, 210, "BEAT 'EM UP", 3);
    DrawStringCentered(ctx, 265, "ENTER - PLAY", 2);
    DrawStringCentered(ctx, 290, "H - HIGH SCORES", 2);
    DrawStringCentered(ctx, 315, "ESC - QUIT", 2);
}

void DrawGame(GameContext *ctx) {
    // Sort items by Y (Depth)
    typedef struct {
        void *ptr;
        double y;
        int type; // 0 = Entity, 1 = Obstacle
    } RenderItem;

    RenderItem items[MAX_STAGE_OBJECTS + 1]; // all stage objects and the player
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

    DrawBackground(ctx);

    // 5. Draw All Items
    for (int i = 0; i < count; i++) {
        if (items[i].type == 0) {
            DrawEntity(ctx, (Entity *)items[i].ptr);
        } else {
            // Draw Rock
            Obstacle *obs = (Obstacle *)items[i].ptr;
            if (ctx->rockImg) {
                // Draw 60 px wide, keeping the proportions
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
            } else {
                DrawBox(ctx->screen, (int)(obs->x - ctx->cameraX) - 30, (int)obs->y - 25, 60, 35,
                        ctx->darkGreen);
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
    if (ctx->comboTextTimer > 0 && !ctx->comboText) {
        DrawStringScaled(ctx->screen, ctx->logicalW - 154, 25, "COMBO!", ctx->charset, 3);
    } else if (ctx->comboTextTimer > 0) {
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

    // Hit streak, under the combo text
    if (ctx->hitStreak > 0 && (!ctx->hitTextImg || !ctx->xImg)) {
        char streakBuf[32];
        snprintf(streakBuf, sizeof(streakBuf), "HIT x%d", ctx->hitStreak);
        int width = (int)strlen(streakBuf) * 16;
        DrawStringScaled(ctx->screen, ctx->logicalW - 10 - width, 70, streakBuf, ctx->charset, 2);
    } else if (ctx->hitStreak > 0) {
        int startX = ctx->logicalW - 100;
        int startY = 90;

        // Animated "HIT" text
        int hFrames = 63;
        int hW = ctx->hitTextImg->w / hFrames;
        int curH = (int)(SDL_GetTicks() / 30) % hFrames;
        SDL_Rect hitSrc = {curH * hW, 0, hW, ctx->hitTextImg->h};
        SDL_Rect hitDst = {startX, startY, hW, ctx->hitTextImg->h};
        SDL_BlitSurface(ctx->hitTextImg, &hitSrc, ctx->screen, &hitDst);
        startY += 60;

        // "X" and the streak number on the next line, aligned to the right edge
        char numBuf[16];
        snprintf(numBuf, sizeof(numBuf), "%d", ctx->hitStreak);
        int digitW = 34;
        startX = ctx->logicalW - 10 - ctx->xImg->w - (int)strlen(numBuf) * digitW;
        SDL_Rect xDst = {startX, startY, ctx->xImg->w, ctx->xImg->h};
        SDL_BlitSurface(ctx->xImg, NULL, ctx->screen, &xDst);
        startX += ctx->xImg->w;

        for (int i = 0; numBuf[i]; i++) {
            SDL_Surface *digitImg = ctx->numImgs[numBuf[i] - '0'];
            if (!digitImg)
                continue;
            SDL_Rect dst = {startX, startY, digitImg->w, digitImg->h};
            SDL_BlitSurface(digitImg, NULL, ctx->screen, &dst);
            startX += digitW;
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

// Every sprite sheet faces right, so the left version is made by mirroring its frames
void LoadAssets(GameContext *ctx) {
    ctx->charset = LoadSprite("cs8x8.bmp");
    ctx->menuBg = LoadImage("menu.bmp");
    ctx->highscoresBg = LoadImage("highscores.bmp");

    const char *bgNames[BG_LAYERS] = {"sky.bmp",  "back_trees.bmp", "crypt.bmp", "graves.bmp",
                                      "wall.bmp", "ground.bmp",     "bones.bmp", "tree.bmp"};
    // Far layers scroll slower than near ones
    double speeds[BG_LAYERS] = {0.1, 0.2, 0.3, 0.4, 0.6, 1.0, 1.0, 1.2};
    for (int i = 0; i < BG_LAYERS; i++) {
        char bgPath[128];
        snprintf(bgPath, sizeof(bgPath), "background/%s", bgNames[i]);
        SDL_Surface *rawImg = LoadImage(bgPath);
        if (!rawImg) {
            printf("Warning: images/%s not found\n", bgPath);
            continue;
        }
        ctx->bgLayers[i].img = ScaleSurface(rawImg, (float)LOGICAL_HEIGHT / rawImg->h);
        ctx->bgLayers[i].scrollSpeed = speeds[i];
    }

    // Player
    ctx->pIdle_R = LoadSprite("samurai/Idle.bmp");
    ctx->pIdle_L = FlipAnim(ctx->pIdle_R, 6);
    ctx->pRun_R = LoadSprite("samurai/Run.bmp");
    ctx->pRun_L = FlipAnim(ctx->pRun_R, 8);
    ctx->pJump_R = LoadSprite("samurai/Jump.bmp");
    ctx->pJump_L = FlipAnim(ctx->pJump_R, 12);
    ctx->pAtk1_R = LoadSprite("samurai/Attack_1.bmp");
    ctx->pAtk1_L = FlipAnim(ctx->pAtk1_R, 6);
    ctx->pAtk2_R = LoadSprite("samurai/Attack_2.bmp");
    ctx->pAtk2_L = FlipAnim(ctx->pAtk2_R, 4);
    ctx->pAtk3_R = LoadSprite("samurai/Attack_3.bmp");
    ctx->pAtk3_L = FlipAnim(ctx->pAtk3_R, 3);
    ctx->pAtk4_R = LoadSprite("samurai/Attack_4.bmp");
    ctx->pAtk4_L = FlipAnim(ctx->pAtk4_R, 4);
    ctx->pShield_R = LoadSprite("samurai/Shield.bmp");
    ctx->pShield_L = FlipAnim(ctx->pShield_R, 2);
    ctx->pHurt_R = LoadSprite("samurai/Hurt.bmp");
    ctx->pHurt_L = FlipAnim(ctx->pHurt_R, 2);
    ctx->pDead_R = LoadSprite("samurai/Dead.bmp");
    ctx->pDead_L = FlipAnim(ctx->pDead_R, 3);

    ctx->rockImg = LoadSprite("rock.bmp");
    ctx->comboText = LoadSprite("combo.bmp");
    ctx->hitTextImg = LoadSprite("hit/hit.bmp");
    ctx->xImg = LoadSprite("hit/x.bmp");
    for (int i = 0; i < 10; i++) {
        char numPath[64];
        snprintf(numPath, sizeof(numPath), "hit/%d.bmp", i);
        ctx->numImgs[i] = LoadSprite(numPath);
    }

    // Dragon
    ctx->dIdle_R = LoadStitchedAnim("small_dragon/Idle", 3);
    ctx->dIdle_L = FlipAnim(ctx->dIdle_R, 3);
    ctx->dWalk_R = LoadStitchedAnim("small_dragon/Walk", 4);
    ctx->dWalk_L = FlipAnim(ctx->dWalk_R, 4);
    ctx->dAtk_R = LoadStitchedAnim("small_dragon/Attack", 3);
    ctx->dAtk_L = FlipAnim(ctx->dAtk_R, 3);
    ctx->dFire_R = LoadStitchedAnim("small_dragon/Fire_Attack", 9);
    ctx->dFire_L = FlipAnim(ctx->dFire_R, 9);
    ctx->dHurt_R = LoadStitchedAnim("small_dragon/Hurt", 2);
    ctx->dHurt_L = FlipAnim(ctx->dHurt_R, 2);
    ctx->dDead_R = LoadStitchedAnim("small_dragon/Death", 4);
    ctx->dDead_L = FlipAnim(ctx->dDead_R, 4);

    // Lizard (CHARGER)
    ctx->lIdle_R = LoadStitchedAnim("lizard/Idle", 3);
    ctx->lIdle_L = FlipAnim(ctx->lIdle_R, 3);
    ctx->lWalk_R = LoadStitchedAnim("lizard/Walk", 6);
    ctx->lWalk_L = FlipAnim(ctx->lWalk_R, 6);
    ctx->lAtk_R = LoadStitchedAnim("lizard/Attack", 5);
    ctx->lAtk_L = FlipAnim(ctx->lAtk_R, 5);
    ctx->lHurt_R = LoadStitchedAnim("lizard/Hurt", 2);
    ctx->lHurt_L = FlipAnim(ctx->lHurt_R, 2);
    ctx->lDead_R = LoadStitchedAnim("lizard/Death", 6);
    ctx->lDead_L = FlipAnim(ctx->lDead_R, 6);

    // Demon
    ctx->dmIdle_R = LoadStitchedAnim("demon/Idle", 3);
    ctx->dmIdle_L = FlipAnim(ctx->dmIdle_R, 3);
    ctx->dmWalk_R = LoadStitchedAnim("demon/Walk", 6);
    ctx->dmWalk_L = FlipAnim(ctx->dmWalk_R, 6);
    ctx->dmAtk_R = LoadStitchedAnim("demon/Attack", 4);
    ctx->dmAtk_L = FlipAnim(ctx->dmAtk_R, 4);
    ctx->dmHurt_R = LoadStitchedAnim("demon/Hurt", 2);
    ctx->dmHurt_L = FlipAnim(ctx->dmHurt_R, 2);
    ctx->dmDead_R = LoadStitchedAnim("demon/Death", 6);
    ctx->dmDead_L = FlipAnim(ctx->dmDead_R, 6);
}

// Frees everything the game allocated. SDL_FreeSurface and free accept NULL.
void Cleanup(GameContext *ctx) {
    SDL_Surface *sprites[] = {
        ctx->pIdle_R,  ctx->pIdle_L,  ctx->pRun_R,    ctx->pRun_L,    ctx->pJump_R, ctx->pJump_L,
        ctx->pAtk1_R,  ctx->pAtk1_L,  ctx->pAtk2_R,   ctx->pAtk2_L,   ctx->pAtk3_R, ctx->pAtk3_L,
        ctx->pAtk4_R,  ctx->pAtk4_L,  ctx->pShield_R, ctx->pShield_L, ctx->pHurt_R, ctx->pHurt_L,
        ctx->pDead_R,  ctx->pDead_L,  ctx->dIdle_R,   ctx->dIdle_L,   ctx->dWalk_R, ctx->dWalk_L,
        ctx->dAtk_R,   ctx->dAtk_L,   ctx->dFire_R,   ctx->dFire_L,   ctx->dHurt_R, ctx->dHurt_L,
        ctx->dDead_R,  ctx->dDead_L,  ctx->lIdle_R,   ctx->lIdle_L,   ctx->lWalk_R, ctx->lWalk_L,
        ctx->lAtk_R,   ctx->lAtk_L,   ctx->lHurt_R,   ctx->lHurt_L,   ctx->lDead_R, ctx->lDead_L,
        ctx->dmIdle_R, ctx->dmIdle_L, ctx->dmWalk_R,  ctx->dmWalk_L,  ctx->dmAtk_R, ctx->dmAtk_L,
        ctx->dmHurt_R, ctx->dmHurt_L, ctx->dmDead_R,  ctx->dmDead_L};
    int spriteCount = sizeof(sprites) / sizeof(sprites[0]);
    for (int i = 0; i < spriteCount; i++)
        SDL_FreeSurface(sprites[i]);
    for (int i = 0; i < BG_LAYERS; i++)
        SDL_FreeSurface(ctx->bgLayers[i].img);
    for (int i = 0; i < 10; i++)
        SDL_FreeSurface(ctx->numImgs[i]);
    SDL_FreeSurface(ctx->charset);
    SDL_FreeSurface(ctx->menuBg);
    SDL_FreeSurface(ctx->highscoresBg);
    SDL_FreeSurface(ctx->rockImg);
    SDL_FreeSurface(ctx->comboText);
    SDL_FreeSurface(ctx->hitTextImg);
    SDL_FreeSurface(ctx->xImg);
    SDL_FreeSurface(ctx->screen);
    FreeStage(ctx);

    if (ctx->scrtex)
        SDL_DestroyTexture(ctx->scrtex);
    if (ctx->renderer)
        SDL_DestroyRenderer(ctx->renderer);
    if (ctx->window)
        SDL_DestroyWindow(ctx->window);
    SDL_Quit();
}

int main(int /*argc*/, char * /*argv*/[]) {
    GameContext ctx = {};
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        printf("SDL Init Failed: %s\n", SDL_GetError());
        return 1;
    }

    // Fixed height, width chosen to match the shape of the screen
    SDL_DisplayMode dm;
    if (SDL_GetDesktopDisplayMode(0, &dm) != 0) {
        dm.w = 1920;
        dm.h = 1080;
        dm.refresh_rate = 60;
    }
    if (dm.refresh_rate <= 0)
        dm.refresh_rate = 60;
    Uint32 minFrame = 1000 / dm.refresh_rate; // shortest frame in milliseconds
    float aspect = (float)dm.w / (float)dm.h;
    ctx.logicalH = LOGICAL_HEIGHT;
    ctx.logicalW = (int)(ctx.logicalH * aspect);

    ctx.window =
        SDL_CreateWindow("Samurai Beatemup", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, dm.w,
                         dm.h, SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_ALLOW_HIGHDPI);
    if (ctx.window) {
        ctx.renderer = SDL_CreateRenderer(ctx.window, -1,
                                          SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!ctx.renderer)
            ctx.renderer = SDL_CreateRenderer(ctx.window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (ctx.renderer) {
        SDL_RenderSetLogicalSize(ctx.renderer, ctx.logicalW, ctx.logicalH);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
        ctx.scrtex = SDL_CreateTexture(ctx.renderer, SDL_PIXELFORMAT_ARGB8888,
                                       SDL_TEXTUREACCESS_STREAMING, ctx.logicalW, ctx.logicalH);
    }
    ctx.screen = SDL_CreateRGBSurface(0, ctx.logicalW, ctx.logicalH, 32, 0x00FF0000, 0x0000FF00,
                                      0x000000FF, 0xFF000000);
    if (!ctx.scrtex || !ctx.screen) {
        printf("Cannot create the window: %s\n", SDL_GetError());
        Cleanup(&ctx);
        return 1;
    }

    LoadAssets(&ctx);
    if (!ctx.charset) {
        printf("Cannot load images/cs8x8.bmp. Run the game from the project folder.\n");
        Cleanup(&ctx);
        return 1;
    }

    ctx.black = 0x000000;
    ctx.green = 0x005500;
    ctx.darkGreen = 0x003300;
    ctx.red = 0xAA0000;
    ctx.blue = 0x0000AA;
    ctx.globalState = STATE_MENU;

    while (!ctx.quit) {
        Uint32 frameStart = SDL_GetTicks();
        HandleInput(&ctx);

        if (ctx.globalState == STATE_GAME) {
            UpdateLogic(&ctx);
            DrawGame(&ctx);
        } else if (ctx.globalState == STATE_WIN || ctx.globalState == STATE_GAMEOVER) {
            // Transition to name input
            ctx.won = (ctx.globalState == STATE_WIN);
            ctx.globalState = STATE_NAME_INPUT;
            ctx.playerName[0] = '\0';
            ctx.nameLen = 0;
            SDL_StartTextInput();
        } else if (ctx.globalState == STATE_NAME_INPUT) {
            char scoreBuf[32];
            snprintf(scoreBuf, sizeof(scoreBuf), "SCORE: %d", ctx.score);
            SDL_FillRect(ctx.screen, NULL, ctx.black);
            DrawStringCentered(&ctx, 130, ctx.won ? "YOU WIN!" : "GAME OVER", 4);
            DrawStringCentered(&ctx, 180, scoreBuf, 1);
            DrawStringCentered(&ctx, 220, "ENTER NAME:", 1);
            DrawStringCentered(&ctx, 240, ctx.playerName, 2);
        } else if (ctx.globalState == STATE_HIGHSCORES) {
            DrawHighScores(&ctx);
        } else {
            DrawMenu(&ctx);
        }

        SDL_UpdateTexture(ctx.scrtex, NULL, ctx.screen->pixels, ctx.screen->pitch);
        SDL_RenderClear(ctx.renderer);
        SDL_RenderCopy(ctx.renderer, ctx.scrtex, NULL, NULL);
        SDL_RenderPresent(ctx.renderer);

        // Without vsync, wait here so the game does not run faster than the screen
        Uint32 frameTime = SDL_GetTicks() - frameStart;
        if (frameTime < minFrame)
            SDL_Delay(minFrame - frameTime);
    }

    Cleanup(&ctx);
    return 0;
}
