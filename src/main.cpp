#define NOMINMAX
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#endif

#if defined(ROBOTPLANET_USE_GLUT)
#include <GL/glut.h>
#else
#include <GL/gl.h>
#include <GL/glu.h>
#endif

static constexpr float PI = 3.1415926535f;
static constexpr float BOSS_ARENA_CENTER_Y = 270.0f;
static constexpr float SHIP_LANDING_Y = 330.0f;
static constexpr float WORLD_MAX_Y = 352.0f;
static constexpr float PLAYER_MAX_Y = 338.0f;

struct Vec3
{
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float X, float Y, float Z) : x(X), y(Y), z(Z) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
};

static float length2D(const Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y); }
static float dist2D(const Vec3& a, const Vec3& b) { return length2D(a - b); }
static Vec3 normalize2D(const Vec3& v)
{
    float len = length2D(v);
    return len > 0.0001f ? Vec3(v.x / len, v.y / len, 0) : Vec3(0, 1, 0);
}
static float randf(float a, float b) { return a + (b - a) * (float(std::rand()) / float(RAND_MAX)); }

enum class GameState { Start, Playing, Win, Lose };
enum class EnemyType { Dog, Alien, Giant };
enum class WeaponType { Blaster, Plasma, ArcCannon };
enum class Difficulty { Easy, Medium, Hard };

struct Player
{
    Vec3 pos{0, -4, 1.1f};
    float yaw = 90;
    float health = 120, maxHealth = 120;
    float shield = 0, maxShield = 100;
    float speed = 11;
    float damage = 18;
    float fireCooldown = 0;
    float dashCooldown = 0;
    int score = 0, currency = 20, skillPoints = 0;
    int healthPotions = 2, shieldPotions = 1, grenades = 2;
    WeaponType weapon = WeaponType::Blaster;
    bool damageSkill = false, plasmaSkill = false, shieldSkill = false, dashSkill = false, bossHunter = false;
};

struct Enemy
{
    EnemyType type = EnemyType::Dog;
    Vec3 pos, spawn;
    float health = 40, maxHealth = 40;
    float speed = 5, damage = 8, attackCooldown = 0, patrolPhase = 0;
    bool alive = true, patrol = false;
};

struct Boss
{
    Vec3 pos{0, BOSS_ARENA_CENTER_Y, 2};
    float health = 7200, maxHealth = 7200;
    float moveTimer = 2, shockTimer = 3, projectileTimer = 3, chargeTimer = 6, attackCooldown = 0;
    bool alive = true, active = false, enraged = false;
    Vec3 chargeDir{0, -1, 0};
};

struct Bullet
{
    Vec3 pos, dir;
    float damage = 10, life = 2.0f, radius = 0.35f;
    bool fromBoss = false;
};

struct Crystal { Vec3 pos; int value = 15; bool alive = true; };
struct PowerCell { Vec3 pos; bool collected = false; };
struct GatePillar { Vec3 pos; float health = 260, maxHealth = 260; bool alive = true; };
struct BeamMirror { Vec3 pos; int angleIndex = 0; bool solved = false; };
struct Particle { Vec3 pos, vel; float r, g, b, life, size; };
struct Decoration { Vec3 pos; float s; int type; };
struct FloatingText { Vec3 pos; std::string text; float r = 1, g = 1, b = 1, life = 1, maxLife = 1; };

static int g_width = 1280, g_height = 720;
static GameState g_state = GameState::Start;
static Difficulty g_difficulty = Difficulty::Medium;
static Player g_player;
static Boss g_boss;
static std::vector<Enemy> g_enemies;
static std::vector<Bullet> g_bullets;
static std::vector<Crystal> g_crystals;
static std::vector<PowerCell> g_cells;
static std::vector<GatePillar> g_gatePillars;
static std::vector<BeamMirror> g_beamMirrors;
static std::vector<Particle> g_particles;
static std::vector<Decoration> g_decor;
static std::vector<Vec3> g_stars;
static std::vector<Vec3> g_horizonStars;
static std::vector<FloatingText> g_floatingTexts;
static int g_areaIndex = -1;
static std::string g_areaTitle = "";
static float g_areaTitleTimer = 0.0f;
static float g_bossIntroTimer = 0.0f;
static bool g_bossIntroShown = false;
static bool g_areaSeen[5] = {};
static bool g_keys[256] = {};
static bool g_special[8] = {};
static bool g_mouseShoot = false;
static bool g_shiftDown = false;
static bool g_rightMouseDashDown = false;
static bool g_hasMouse = false;
static int g_lastMouseX = 0, g_lastMouseY = 0;
static float g_cameraYaw = 90.0f;
static float g_cameraPitch = 22.0f;
static Vec3 g_cameraEye;
static Vec3 g_cameraTarget;
static bool g_cameraInitialized = false;
static float g_cameraShake = 0.0f;
static bool g_shopOpen = false, g_skillOpen = false, g_gateOpen = false;
static bool g_secondGateOpen = false;
static bool g_thirdGateOpen = false;
static bool g_thirdGateSolvedTextShown = false;
static int g_cellsCollected = 0;
static float g_lastTime = 0, g_subtitleTimer = 0, g_scoreTimer = 0;
static std::string g_subtitle = "";
static GLUquadric* g_quadric = nullptr;

#if !defined(ROBOTPLANET_USE_GLUT)
static HDC g_hdc = nullptr;
static HGLRC g_hrc = nullptr;
static HWND g_hwnd = nullptr;
static bool g_running = true;
static GLuint g_fontBase = 0;
#endif

#ifdef _WIN32
static std::vector<unsigned char> g_musicWav;
#endif

static void showSubtitle(const std::string& s, float seconds = 4.0f)
{
    g_subtitle = s;
    g_subtitleTimer = seconds;
}

static const char* difficultyName()
{
    switch (g_difficulty)
    {
    case Difficulty::Easy: return "Easy";
    case Difficulty::Hard: return "Hard";
    default: return "Medium";
    }
}

static float difficultyEnemyHealthScale()
{
    switch (g_difficulty)
    {
    case Difficulty::Easy: return 0.72f;
    case Difficulty::Hard: return 1.32f;
    default: return 1.0f;
    }
}

static float difficultyEnemySpeedScale()
{
    switch (g_difficulty)
    {
    case Difficulty::Easy: return 0.86f;
    case Difficulty::Hard: return 1.14f;
    default: return 1.0f;
    }
}

static float difficultyIncomingDamageScale()
{
    switch (g_difficulty)
    {
    case Difficulty::Easy: return 0.65f;
    case Difficulty::Hard: return 1.34f;
    default: return 1.0f;
    }
}

static float difficultyBossHealthScale()
{
    switch (g_difficulty)
    {
    case Difficulty::Easy: return 0.75f;
    case Difficulty::Hard: return 1.35f;
    default: return 1.0f;
    }
}

static float difficultyPillarHealthScale()
{
    switch (g_difficulty)
    {
    case Difficulty::Easy: return 0.75f;
    case Difficulty::Hard: return 1.30f;
    default: return 1.0f;
    }
}

static float difficultyRewardScale()
{
    switch (g_difficulty)
    {
    case Difficulty::Easy: return 1.25f;
    case Difficulty::Hard: return 0.82f;
    default: return 1.0f;
    }
}

static float difficultyScoreScale()
{
    switch (g_difficulty)
    {
    case Difficulty::Easy: return 0.90f;
    case Difficulty::Hard: return 1.20f;
    default: return 1.0f;
    }
}

static int scaledValue(int value, float scale)
{
    return std::max(1, int(std::round(float(value) * scale)));
}

static int scaledScore(int score)
{
    return scaledValue(score, difficultyScoreScale());
}

static int scaledReward(int reward)
{
    return scaledValue(reward, difficultyRewardScale());
}

static int scaledSkillPoints(int points)
{
    return scaledValue(points, difficultyRewardScale());
}

static void configurePlayerForDifficulty()
{
    if (g_difficulty == Difficulty::Easy)
    {
        g_player.maxHealth = 155;
        g_player.health = g_player.maxHealth;
        g_player.maxShield = 125;
        g_player.shield = 45;
        g_player.speed = 12.2f;
        g_player.currency = 45;
        g_player.healthPotions = 3;
        g_player.shieldPotions = 2;
        g_player.grenades = 3;
    }
    else if (g_difficulty == Difficulty::Hard)
    {
        g_player.maxHealth = 100;
        g_player.health = g_player.maxHealth;
        g_player.maxShield = 80;
        g_player.shield = 0;
        g_player.speed = 10.2f;
        g_player.currency = 10;
        g_player.healthPotions = 1;
        g_player.shieldPotions = 0;
        g_player.grenades = 1;
    }
}

static void awardEnemyKill(EnemyType type)
{
    int baseScore = type == EnemyType::Dog ? 120 : (type == EnemyType::Alien ? 220 : 360);
    int baseSkill = type == EnemyType::Dog ? 1 : (type == EnemyType::Alien ? 2 : 3);
    g_player.score += scaledScore(baseScore);
    g_player.skillPoints += scaledSkillPoints(baseSkill);
}

static std::string rankText(int score)
{
    if (score >= 2500) return "S Rank";
    if (score >= 1800) return "A Rank";
    if (score >= 1000) return "B Rank";
    return "C Rank";
}

static int areaIndexFromY(float y)
{
    if (y < 35.0f) return 0;
    if (y < 105.0f) return 1;
    if (y < 168.0f) return 2;
    if (y < 220.0f) return 3;
    return 4;
}

static std::string areaNameFromIndex(int idx)
{
    switch (idx)
    {
    case 0: return "CRASH SITE";
    case 1: return "CRYSTAL FIELD";
    case 2: return "TITAN GATE";
    case 3: return "COSMIC BEAM GATE";
    default: return "BOSS ARENA";
    }
}

static void addFloatingText(const Vec3& pos, const std::string& text, float r, float g, float b, float life = 1.8f)
{
    FloatingText ft;
    ft.pos = pos; ft.text = text; ft.r = r; ft.g = g; ft.b = b; ft.life = life; ft.maxLife = life;
    g_floatingTexts.push_back(ft);
}

static void triggerAreaTitle(int idx)
{
    if (idx < 0 || idx >= 5) return;

    // Update the current area index every time, but show each area title only once per restart.
    g_areaIndex = idx;
    if (g_areaSeen[idx]) return;

    g_areaSeen[idx] = true;
    g_areaTitle = areaNameFromIndex(idx);
    g_areaTitleTimer = 3.0f;
    if (idx == 3)
    {
        showSubtitle("Robot: These crystals are redirecting the ship beacon. I need to align the signal.", 5.0f);
    }
    else
    {
        showSubtitle("Entering " + g_areaTitle, 2.25f);
    }
}

static void addParticles(const Vec3& p, float r, float g, float b, int count, float power)
{
    for (int i = 0; i < count; ++i)
    {
        Particle q;
        q.pos = p;
        q.vel = Vec3(randf(-1, 1), randf(-1, 1), randf(0.2f, 1.5f)) * power;
        q.r = r; q.g = g; q.b = b;
        q.life = randf(0.45f, 1.4f);
        q.size = randf(0.08f, 0.28f);
        g_particles.push_back(q);
    }
}

static void damagePlayer(float amount)
{
    amount *= difficultyIncomingDamageScale();
    if (g_player.shieldSkill)
    {
        amount *= 0.88f;
    }
    if (g_player.shield > 0)
    {
        float blocked = std::min(g_player.shield, amount);
        g_player.shield -= blocked;
        amount -= blocked;
    }
    g_player.health -= amount;
    if (g_player.health <= 0)
    {
        g_player.health = 0;
        g_state = GameState::Lose;
        showSubtitle("Robot systems offline. Press R to restart.", 99);
    }
}

static void spawnEnemy(EnemyType type, Vec3 p, float difficulty, bool patrol)
{
    Enemy e;
    e.type = type;
    e.pos = p;
    e.spawn = p;
    e.patrol = patrol;
    if (type == EnemyType::Dog)
    {
        e.maxHealth = 42 * difficulty;
        e.speed = 9.4f + difficulty * 1.18f;
        e.damage = 7.4f * difficulty;
    }
    else if (type == EnemyType::Alien)
    {
        e.maxHealth = 92 * difficulty;
        e.speed = 5.65f + difficulty * 0.72f;
        e.damage = 13.2f * difficulty;
    }
    else
    {
        e.maxHealth = 245 * difficulty;
        e.speed = 4.75f + difficulty * 0.46f;
        e.damage = 22.0f * difficulty;
    }
    e.health = e.maxHealth;
    e.maxHealth *= difficultyEnemyHealthScale();
    e.health = e.maxHealth;
    e.speed *= difficultyEnemySpeedScale();
    g_enemies.push_back(e);
}

static int activeGatePillars()
{
    int count = 0;
    for (const GatePillar& p : g_gatePillars)
    {
        if (p.alive) ++count;
    }
    return count;
}

static bool isCorrectBeamMirrorAngle(size_t i)
{
    static const int solution[3] = {2, 5, 1};
    return i < 3 && g_beamMirrors[i].angleIndex == solution[i];
}

static void checkThirdGatePuzzle()
{
    bool solved = g_beamMirrors.size() == 3;
    for (size_t i = 0; i < g_beamMirrors.size(); ++i)
    {
        g_beamMirrors[i].solved = isCorrectBeamMirrorAngle(i);
        solved = solved && g_beamMirrors[i].solved;
    }

    if (solved && !g_thirdGateOpen)
    {
        g_thirdGateOpen = true;
        g_thirdGateSolvedTextShown = true;
        g_player.score += scaledScore(500);
        addParticles({0,207,2.5f}, .05f, .9f, 1.0f, 120, 4.8f);
        addFloatingText({0,207,5.2f}, "COSMIC BEAM ALIGNED", .05f, .95f, 1.0f, 3.0f);
        showSubtitle("The cosmic signal locks in. Final gate opening.", 5);
    }
}

static void resetGame()
{
    g_state = GameState::Start;
    g_player = Player();
    configurePlayerForDifficulty();
    g_boss = Boss();
    g_boss.maxHealth *= difficultyBossHealthScale();
    g_boss.health = g_boss.maxHealth;
    g_enemies.clear();
    g_bullets.clear();
    g_crystals.clear();
    g_cells.clear();
    g_gatePillars.clear();
    g_beamMirrors.clear();
    g_particles.clear();
    g_decor.clear();
    g_floatingTexts.clear();
    g_shopOpen = false;
    g_skillOpen = false;
    g_gateOpen = false;
    g_secondGateOpen = false;
    g_thirdGateOpen = false;
    g_thirdGateSolvedTextShown = false;
    g_cellsCollected = 0;
    g_scoreTimer = 0;
    g_areaIndex = -1;
    g_areaTitle = "";
    g_areaTitleTimer = 0.0f;
    g_bossIntroTimer = 0.0f;
    g_bossIntroShown = false;
    for (int i = 0; i < 5; ++i) g_areaSeen[i] = false;
    g_cameraYaw = 90.0f;
    g_cameraPitch = 22.0f;
    g_cameraInitialized = false;
    g_cameraShake = 0.0f;
    g_mouseShoot = false;
    g_shiftDown = false;
    g_rightMouseDashDown = false;
    g_hasMouse = false;
    showSubtitle("Robot: That wreckage trail is mine. The ship survived. I just have to reach it.", 6);

    // Opening encounter: exactly three early dogs.
    spawnEnemy(EnemyType::Dog, {-5, 18, 1}, 0.95f, false);
    spawnEnemy(EnemyType::Dog, {5, 24, 1}, 1.05f, false);
    spawnEnemy(EnemyType::Dog, {-7, 32, 1}, 1.15f, false);

    spawnEnemy(EnemyType::Alien, {8, 64, 1}, 1.15f, true);
    spawnEnemy(EnemyType::Alien, {-8, 76, 1}, 1.3f, true);

    // Gate 1 guardian: one slow giant near the first power-cell gate.
    spawnEnemy(EnemyType::Giant, {13, 100, 1}, 0.85f, true);

    // First gate / Titan Gate approach: only three additional dogs after the opening three.
    // Later dogs remain in their later areas, but their aggro range is limited so they do not rush the first gate.
    spawnEnemy(EnemyType::Dog, {-7, 112, 1}, 1.35f, false);
    spawnEnemy(EnemyType::Dog, {7, 124, 1}, 1.45f, false);
    spawnEnemy(EnemyType::Dog, {0, 148, 1}, 1.55f, false);

    spawnEnemy(EnemyType::Alien, {8, 132, 1}, 2.3f, false);
    spawnEnemy(EnemyType::Alien, {-8, 142, 1}, 2.55f, false);
    spawnEnemy(EnemyType::Giant, {-9, 139, 1}, 1.3f, true);
    spawnEnemy(EnemyType::Giant, {9, 154, 1}, 1.45f, true);

    spawnEnemy(EnemyType::Dog, {-21, 176, 1}, 2.75f, false);
    spawnEnemy(EnemyType::Dog, {21, 184, 1}, 2.95f, false);
    spawnEnemy(EnemyType::Alien, {-24, 198, 1}, 3.1f, false);
    spawnEnemy(EnemyType::Alien, {24, 202, 1}, 3.2f, false);
    spawnEnemy(EnemyType::Giant, {0, 196, 1}, 1.55f, true);
    spawnEnemy(EnemyType::Alien, {0, 211, 1}, 3.35f, false);
    spawnEnemy(EnemyType::Dog, {-20, 216, 1}, 2.85f, false);
    spawnEnemy(EnemyType::Dog, {20, 218, 1}, 2.95f, false);
    spawnEnemy(EnemyType::Giant, {0, 214, 1}, 2.15f, false);
    spawnEnemy(EnemyType::Giant, {0, 229, 1}, 1.75f, false);
    spawnEnemy(EnemyType::Dog, {-18, 244, 1}, 3.25f, false);
    spawnEnemy(EnemyType::Dog, {18, 250, 1}, 3.3f, false);
    spawnEnemy(EnemyType::Dog, {-12, 260, 1}, 3.4f, false);
    spawnEnemy(EnemyType::Dog, {12, 266, 1}, 3.45f, false);
    spawnEnemy(EnemyType::Alien, {-22, 258, 1}, 3.55f, false);
    spawnEnemy(EnemyType::Alien, {22, 272, 1}, 3.65f, false);

    for (int i = 0; i < 18; ++i)
        g_crystals.push_back({{randf(-14, 14), randf(34, 58), 1.0f}, 12 + (i % 4) * 5, true});
    g_cells.push_back({{-10, 72, 1.2f}, false});
    g_cells.push_back({{11, 84, 1.2f}, false});
    g_cells.push_back({{0, 97, 1.2f}, false});
    // Titan Gate pillars spread across the area instead of sitting directly in front of Gate 2.
    g_gatePillars.push_back({{-18, 126, 1.6f}, 360, 360, true});
    g_gatePillars.push_back({{18, 144, 1.6f}, 430, 430, true});
    g_gatePillars.push_back({{-6, 160, 1.6f}, 360, 360, true});
    for (GatePillar& pillar : g_gatePillars)
    {
        pillar.maxHealth *= difficultyPillarHealthScale();
        pillar.health = pillar.maxHealth;
    }

    g_beamMirrors.push_back({{-14, 184, 1.2f}, 0, false});
    g_beamMirrors.push_back({{14, 193, 1.2f}, 3, false});
    g_beamMirrors.push_back({{0, 201, 1.2f}, 6, false});
    checkThirdGatePuzzle();

    for (int i = 0; i < 315; ++i)
        g_decor.push_back({{randf(-58, 58), randf(-8, WORLD_MAX_Y - 8.0f), 0}, randf(0.5f, 2.7f), i % 6});
}

static void initStars()
{
    std::srand(7);
    g_stars.clear();
    g_horizonStars.clear();
    for (int i = 0; i < 2600; ++i)
    {
        float a = randf(0, 2.0f * PI);
        float r = randf(60.0f, 250.0f);
        g_stars.push_back({std::cos(a) * r, std::sin(a) * r, randf(34.0f, 165.0f)});
    }
    for (int i = 0; i < 1250; ++i)
    {
        float a = randf(0, 2.0f * PI);
        float r = randf(42.0f, 205.0f);
        g_horizonStars.push_back({std::cos(a) * r, std::sin(a) * r, randf(2.5f, 36.0f)});
    }
    std::srand(unsigned(std::time(nullptr)));
}

static float terrainHeight(float x, float y)
{
    float waves = std::sin(x * 0.17f) * 0.15f + std::cos(y * 0.105f) * 0.18f;
    float ridges = std::sin((x + y) * 0.055f) * 0.10f;
    return waves + ridges;
}

static void setMaterial(float r, float g, float b, float emission = 0.0f)
{
    GLfloat diff[] = {r, g, b, 1};
    GLfloat amb[] = {r * 0.35f + emission, g * 0.35f + emission, b * 0.35f + emission, 1};
    GLfloat spec[] = {0.18f, 0.18f, 0.22f, 1};
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, diff);
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, amb);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spec);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 28);
    glColor3f(r + emission, g + emission, b + emission);
}

static std::string skillStatus()
{
    std::string status = "Skills:";
    status += g_player.damageSkill ? " DMG" : " -";
    status += g_player.plasmaSkill ? " PLASMA" : "";
    status += g_player.shieldSkill ? " SHIELD+" : "";
    status += g_player.dashSkill ? " DASH" : "";
    status += g_player.bossHunter ? " BOSS+" : "";
    return status;
}

static void cube(float sx, float sy, float sz)
{
    glPushMatrix();
    glScalef(sx, sy, sz);
    glBegin(GL_QUADS);
    glNormal3f(0,0,1); glVertex3f(-.5f,-.5f,.5f); glVertex3f(.5f,-.5f,.5f); glVertex3f(.5f,.5f,.5f); glVertex3f(-.5f,.5f,.5f);
    glNormal3f(0,0,-1); glVertex3f(-.5f,.5f,-.5f); glVertex3f(.5f,.5f,-.5f); glVertex3f(.5f,-.5f,-.5f); glVertex3f(-.5f,-.5f,-.5f);
    glNormal3f(1,0,0); glVertex3f(.5f,-.5f,-.5f); glVertex3f(.5f,.5f,-.5f); glVertex3f(.5f,.5f,.5f); glVertex3f(.5f,-.5f,.5f);
    glNormal3f(-1,0,0); glVertex3f(-.5f,.5f,-.5f); glVertex3f(-.5f,-.5f,-.5f); glVertex3f(-.5f,-.5f,.5f); glVertex3f(-.5f,.5f,.5f);
    glNormal3f(0,1,0); glVertex3f(.5f,.5f,-.5f); glVertex3f(-.5f,.5f,-.5f); glVertex3f(-.5f,.5f,.5f); glVertex3f(.5f,.5f,.5f);
    glNormal3f(0,-1,0); glVertex3f(-.5f,-.5f,-.5f); glVertex3f(.5f,-.5f,-.5f); glVertex3f(.5f,-.5f,.5f); glVertex3f(-.5f,-.5f,.5f);
    glEnd();
    glPopMatrix();
}

static void sphere(float radius)
{
    gluSphere(g_quadric, radius, 18, 12);
}

static void cylinder(float radius, float height)
{
    glPushMatrix();
    glTranslatef(0, 0, -height * 0.5f);
    gluCylinder(g_quadric, radius, radius, height, 16, 2);
    glPopMatrix();
}

static void cone(float radius, float height)
{
    glPushMatrix();
    glTranslatef(0, 0, -height * 0.5f);
    gluCylinder(g_quadric, radius, 0, height, 16, 2);
    glPopMatrix();
}

static void drawRobot(const Player& p)
{
    glPushMatrix();
    glTranslatef(p.pos.x, p.pos.y, p.pos.z);
    glRotatef(p.yaw - 90, 0, 0, 1);
    setMaterial(0.45f, 0.55f, 0.68f); cube(1.1f, 0.75f, 1.6f);
    glPushMatrix(); glTranslatef(0, 0, 1.15f); setMaterial(0.58f, 0.68f, 0.8f); cube(0.82f, 0.62f, 0.58f); glPopMatrix();
    glPushMatrix(); glTranslatef(.28f,-.22f,1.28f); setMaterial(.0f,.85f,1.0f,.5f); sphere(.08f); glPopMatrix();
    glPushMatrix(); glTranslatef(.28f,.22f,1.28f); setMaterial(.0f,.85f,1.0f,.5f); sphere(.08f); glPopMatrix();
    glPushMatrix(); glTranslatef(.02f,0,.88f); setMaterial(.05f,.09f,.14f); cube(.72f,.68f,.14f); glPopMatrix();
    glPushMatrix(); glTranslatef(.55f,-.58f,.65f); setMaterial(.18f,.24f,.34f); cube(.35f,.35f,.5f); glPopMatrix();
    glPushMatrix(); glTranslatef(.55f,.58f,.65f); setMaterial(.18f,.24f,.34f); cube(.35f,.35f,.5f); glPopMatrix();
    glPushMatrix(); glTranslatef(0.42f, 0, 0.25f); setMaterial(0.0f, 0.85f, 1.0f, .3f); sphere(.16f); glPopMatrix();
    glPushMatrix(); glTranslatef(.7f, -.55f, .1f); glRotatef(12, 1, 0, 0); setMaterial(.25f,.32f,.42f); cylinder(.14f,1.2f); glPopMatrix();
    glPushMatrix(); glTranslatef(.7f, .55f, .1f); glRotatef(-12, 1, 0, 0); setMaterial(.25f,.32f,.42f); cylinder(.14f,1.2f); glPopMatrix();
    glPushMatrix(); glTranslatef(1.18f,0,.26f); glRotatef(90,0,1,0); setMaterial(.05f,.09f,.13f); cylinder(.12f,.78f); glPopMatrix();
    glPushMatrix(); glTranslatef(1.62f,0,.26f); setMaterial(.02f,.85f,1,.35f); sphere(.13f); glPopMatrix();
    glPushMatrix(); glTranslatef(0, -.28f, -1.05f); setMaterial(.18f,.23f,.3f); cylinder(.16f,1.25f); glPopMatrix();
    glPushMatrix(); glTranslatef(0, .28f, -1.05f); setMaterial(.18f,.23f,.3f); cylinder(.16f,1.25f); glPopMatrix();
    if (p.plasmaSkill)
    {
        glPushMatrix(); glTranslatef(.78f,0,.85f); setMaterial(.02f,.9f,1.0f,.45f); sphere(.13f); glPopMatrix();
    }
    if (p.damageSkill)
    {
        glPushMatrix(); glTranslatef(.8f,-.62f,.1f); setMaterial(1.0f,.25f,.05f,.35f); sphere(.12f); glPopMatrix();
    }
    if (p.shieldSkill)
    {
        glPushMatrix(); glTranslatef(0,0,.2f); setMaterial(.05f,.45f,1.0f,.18f); sphere(1.08f); glPopMatrix();
    }
    if (p.dashSkill)
    {
        glPushMatrix(); glTranslatef(-.65f,0,-.15f); setMaterial(.0f,.9f,1.0f,.35f); cone(.22f,.7f); glPopMatrix();
    }
    if (p.bossHunter)
    {
        glPushMatrix(); glTranslatef(.48f,0,1.48f); setMaterial(1.0f,.05f,.35f,.45f); sphere(.1f); glPopMatrix();
    }
    glPopMatrix();
}

static void drawDog(const Enemy& e)
{
    glPushMatrix();
    glTranslatef(e.pos.x, e.pos.y, 0.7f);
    Vec3 face = normalize2D(g_player.pos - e.pos);
    glRotatef(std::atan2(face.y, face.x) * 180.0f / PI, 0, 0, 1);
    setMaterial(0.18f, 0.015f, 0.025f); cube(1.75f, .82f, .58f);
    glPushMatrix(); glTranslatef(.95f,0,.18f); setMaterial(.46f,.04f,.07f,.18f); sphere(.4f); glPopMatrix();
    glPushMatrix(); glTranslatef(1.25f,-.14f,.28f); setMaterial(1,.08f,.05f,.45f); sphere(.075f); glPopMatrix();
    glPushMatrix(); glTranslatef(1.25f,.14f,.28f); setMaterial(1,.08f,.05f,.45f); sphere(.075f); glPopMatrix();
    glPushMatrix(); glTranslatef(1.28f,0,-.02f); setMaterial(.02f,.02f,.02f); cube(.35f,.28f,.12f); glPopMatrix();
    glPushMatrix(); glTranslatef(1.52f,-.11f,-.10f); glRotatef(90,0,1,0); setMaterial(.88f,.82f,.66f); cone(.045f,.28f); glPopMatrix();
    glPushMatrix(); glTranslatef(1.52f,.11f,-.10f); glRotatef(90,0,1,0); setMaterial(.88f,.82f,.66f); cone(.045f,.28f); glPopMatrix();
    glPushMatrix(); glTranslatef(.94f,-.32f,.58f); glRotatef(30,1,0,0); setMaterial(.18f,.0f,.2f); cone(.16f,.48f); glPopMatrix();
    glPushMatrix(); glTranslatef(.94f,.32f,.58f); glRotatef(-30,1,0,0); setMaterial(.18f,.0f,.2f); cone(.16f,.48f); glPopMatrix();
    for (float sx : {-0.45f, 0.45f}) for (float sy : {-0.28f, 0.28f})
    {
        glPushMatrix(); glTranslatef(sx, sy, -.62f); setMaterial(.07f,.012f,.018f); cylinder(.08f,.9f); glPopMatrix();
        glPushMatrix(); glTranslatef(sx + .18f, sy, -1.10f); glRotatef(90,0,1,0); setMaterial(.08f,.0f,.0f); cone(.06f,.26f); glPopMatrix();
    }
    for (float sx : {-0.55f, -0.15f, 0.25f})
    { glPushMatrix(); glTranslatef(sx,0,.55f); glRotatef(90,0,1,0); setMaterial(.55f,.03f,.85f,.18f); cone(.12f,.42f); glPopMatrix(); }
    glPushMatrix(); glTranslatef(-1.05f,0,.22f); glRotatef(-90,0,1,0); setMaterial(.24f,.0f,.28f,.18f); cone(.18f,.9f); glPopMatrix();
    glPopMatrix();
}

static void drawAlien(const Enemy& e)
{
    glPushMatrix();
    glTranslatef(e.pos.x, e.pos.y, 1.4f);
    Vec3 face = normalize2D(g_player.pos - e.pos);
    glRotatef(std::atan2(face.y, face.x) * 180.0f / PI - 90.0f, 0, 0, 1);
    setMaterial(.12f,.34f,.18f); cylinder(.48f,2.05f);
    glPushMatrix(); glTranslatef(0,0,1.3f); setMaterial(.48f,.08f,.7f,.16f); sphere(.52f); glPopMatrix();
    glPushMatrix(); glTranslatef(.12f,-.18f,1.42f); setMaterial(.04f,1,.3f,.45f); sphere(.075f); glPopMatrix();
    glPushMatrix(); glTranslatef(.12f,.18f,1.42f); setMaterial(.04f,1,.3f,.45f); sphere(.075f); glPopMatrix();
    glPushMatrix(); glTranslatef(.18f,-.78f,.35f); glRotatef(18,1,0,0); setMaterial(.06f,.72f,.28f,.18f); cube(.24f,1.35f,.22f); glPopMatrix();
    glPushMatrix(); glTranslatef(.18f,.78f,.35f); glRotatef(-18,1,0,0); setMaterial(.06f,.72f,.28f,.18f); cube(.24f,1.35f,.22f); glPopMatrix();
    glPushMatrix(); glTranslatef(.2f,-1.48f,.28f); glRotatef(90,0,1,0); setMaterial(.72f,.9f,.55f); cone(.08f,.42f); glPopMatrix();
    glPushMatrix(); glTranslatef(.2f,1.48f,.28f); glRotatef(90,0,1,0); setMaterial(.72f,.9f,.55f); cone(.08f,.42f); glPopMatrix();
    glPushMatrix(); glTranslatef(0,-.26f,-1.0f); setMaterial(.08f,.22f,.12f); cylinder(.12f,.95f); glPopMatrix();
    glPushMatrix(); glTranslatef(0,.26f,-1.0f); setMaterial(.08f,.22f,.12f); cylinder(.12f,.95f); glPopMatrix();
    glPushMatrix(); glTranslatef(0,0,2.0f); setMaterial(.55f,.06f,1,.2f); cone(.14f,.8f); glPopMatrix();
    for (float sy : {-0.42f, 0.42f})
    { glPushMatrix(); glTranslatef(-.44f,sy,.62f); glRotatef(-70,0,1,0); setMaterial(.32f,.04f,.55f,.12f); cone(.12f,.65f); glPopMatrix(); }
    glPopMatrix();
}

static void drawGiant(const Enemy& e)
{
    glPushMatrix();
    glTranslatef(e.pos.x, e.pos.y, 2.3f);
    Vec3 face = normalize2D(g_player.pos - e.pos);
    glRotatef(std::atan2(face.y, face.x) * 180.0f / PI - 90.0f, 0, 0, 1);
    float pulse = 1.0f + std::sin(float(std::clock()) / float(CLOCKS_PER_SEC) * 4.0f + e.pos.x) * .06f;
    setMaterial(.18f,.08f,.22f); cylinder(.82f * pulse,3.0f);
    glPushMatrix(); glTranslatef(0,0,1.95f); setMaterial(.35f,.06f,.48f,.18f); sphere(.82f); glPopMatrix();
    glPushMatrix(); glTranslatef(.22f,-.28f,2.12f); setMaterial(1,.12f,.08f,.45f); sphere(.12f); glPopMatrix();
    glPushMatrix(); glTranslatef(.22f,.28f,2.12f); setMaterial(1,.12f,.08f,.45f); sphere(.12f); glPopMatrix();
    for (float sy : {-1.08f, 1.08f})
    {
        glPushMatrix(); glTranslatef(.1f, sy, .62f); glRotatef(sy < 0 ? 22 : -22, 1,0,0); setMaterial(.16f,.04f,.2f); cube(.42f,1.85f,.34f); glPopMatrix();
        glPushMatrix(); glTranslatef(.1f, sy * 1.92f, .34f); glRotatef(90,0,1,0); setMaterial(.95f,.08f,.18f,.18f); cone(.18f,.75f); glPopMatrix();
    }
    for (float sy : {-0.38f, 0.38f})
    {
        glPushMatrix(); glTranslatef(0, sy, -1.55f); setMaterial(.10f,.035f,.13f); cylinder(.22f,1.55f); glPopMatrix();
        glPushMatrix(); glTranslatef(.18f, sy, -2.32f); setMaterial(.08f,.02f,.11f); cube(.75f,.35f,.22f); glPopMatrix();
    }
    for (int i = 0; i < 5; ++i)
    {
        glPushMatrix();
        glTranslatef(-.28f, -.52f + i*.26f, 2.82f);
        glRotatef(-70,0,1,0);
        setMaterial(.55f,.02f,.75f,.2f);
        cone(.09f,.6f);
        glPopMatrix();
    }
    glPushMatrix(); glTranslatef(.58f,0,.8f); setMaterial(.9f,.05f,.12f,.42f); sphere(.28f); glPopMatrix();
    glPopMatrix();
}

static void drawBoss()
{
    if (!g_boss.alive) return;
    const float tsec = float(std::clock()) / float(CLOCKS_PER_SEC);
    float ragePulse = g_boss.enraged ? 1.0f + std::sin(tsec * 8.0f) * .16f : 1.0f;
    glPushMatrix();
    glTranslatef(g_boss.pos.x, g_boss.pos.y, 2.6f);
    setMaterial(g_boss.enraged ? .28f : .12f, .01f, g_boss.enraged ? .28f : .18f, g_boss.enraged ? .12f : 0.0f); sphere(2.4f * ragePulse);
    glPushMatrix(); glTranslatef(.9f,0,2.0f); setMaterial(.25f,.02f,.34f); sphere(1.2f); glPopMatrix();
    glPushMatrix(); glTranslatef(1.6f,-.9f,2.9f); glRotatef(35,0,1,0); setMaterial(.8f,.05f,1,.25f); cone(.22f,1.9f); glPopMatrix();
    glPushMatrix(); glTranslatef(1.6f,.9f,2.9f); glRotatef(35,0,1,0); setMaterial(.8f,.05f,1,.25f); cone(.22f,1.9f); glPopMatrix();
    glPushMatrix(); glTranslatef(1.9f,0,.2f); setMaterial(1,.02f,.3f,.55f); sphere(.55f); glPopMatrix();
    glPushMatrix(); glTranslatef(.3f,-2.4f,.3f); setMaterial(.08f,0,.12f); cube(.6f,2.5f,.45f); glPopMatrix();
    glPushMatrix(); glTranslatef(.3f,2.4f,.3f); setMaterial(.08f,0,.12f); cube(.6f,2.5f,.45f); glPopMatrix();
    for (int i = 0; i < 8; ++i)
    {
        float a = float(i) * PI * 0.25f + float(std::clock() % 5000) * 0.0014f;
        glPushMatrix();
        glTranslatef(std::cos(a) * 3.2f, std::sin(a) * 3.2f, 1.2f + std::sin(a * 2.0f) * .45f);
        glRotatef(a * 120.0f, 0, 0, 1);
        setMaterial(.8f,.06f,1.0f,.32f);
        cone(.18f,.9f);
        glPopMatrix();
    }
    glPushMatrix(); glTranslatef(-.8f,0,-.65f); setMaterial(.32f,.0f,.4f,.12f); sphere(1.15f); glPopMatrix();
    if (g_boss.enraged)
    {
        for (int i = 0; i < 14; ++i)
        {
            float a = i * 2.0f * PI / 14.0f - tsec * 2.4f;
            glPushMatrix();
            glTranslatef(std::cos(a) * 4.2f, std::sin(a) * 4.2f, 1.5f + std::sin(a * 3.0f + tsec) * .6f);
            setMaterial(1.0f,.05f,.55f,.45f);
            sphere(.16f);
            glPopMatrix();
        }
    }
    glPopMatrix();
}

static void drawWorld()
{
    const float tsec = float(std::clock()) / float(CLOCKS_PER_SEC);
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glBegin(GL_QUADS);
    glColor3f(0.015f, 0.004f, 0.045f); glVertex3f(g_player.pos.x-260,g_player.pos.y-210,120);
    glColor3f(0.13f, 0.025f, 0.22f); glVertex3f(g_player.pos.x+260,g_player.pos.y-210,120);
    glColor3f(0.035f, 0.012f, 0.12f); glVertex3f(g_player.pos.x+260,g_player.pos.y+270,120);
    glColor3f(0.16f, 0.05f, 0.30f); glVertex3f(g_player.pos.x-260,g_player.pos.y+270,120);
    glEnd();

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= 36; ++i)
    {
        float u = i / 36.0f;
        float x = g_player.pos.x - 180.0f + u * 360.0f;
        float y = g_player.pos.y + 76.0f + std::sin(u * PI * 2.0f + tsec * .25f) * 22.0f;
        glColor4f(0.08f, 0.65f, 1.0f, 0.18f); glVertex3f(x, y, 60.0f + std::sin(u * 10.0f + tsec) * 4.0f);
        glColor4f(0.88f, 0.16f, 1.0f, 0.10f); glVertex3f(x, y + 18.0f, 74.0f + std::cos(u * 8.0f) * 5.0f);
    }
    glEnd();

    glPointSize(3.6f);
    glBegin(GL_POINTS);
    for (size_t i = 0; i < g_stars.size(); ++i)
    {
        const Vec3& s = g_stars[i];
        float twinkle = .16f * std::sin(tsec * (1.2f + float(i % 7) * .13f) + float(i));
        if (i % 11 == 0) glColor4f(1.0f, .86f + twinkle, .42f, .95f);
        else if (i % 5 == 0) glColor4f(.62f, .82f + twinkle, 1.0f, .9f);
        else glColor4f(.86f + twinkle, .88f + twinkle, 1.0f, .86f);
        glVertex3f(g_player.pos.x + s.x, g_player.pos.y + s.y, s.z);
    }
    glEnd();
    glPointSize(2.8f);
    glBegin(GL_POINTS);
    for (size_t i = 0; i < g_horizonStars.size(); ++i)
    {
        const Vec3& s = g_horizonStars[i];
        float shimmer = .18f * std::sin(tsec * (1.6f + float(i % 9) * .08f) + float(i) * .37f);
        if (i % 6 == 0) glColor4f(.95f, .72f + shimmer, 1.0f, .68f);
        else if (i % 4 == 0) glColor4f(.35f, .95f + shimmer, 1.0f, .62f);
        else glColor4f(.9f + shimmer, .9f + shimmer, 1.0f, .56f);
        glVertex3f(g_player.pos.x + s.x, g_player.pos.y + s.y, s.z);
    }
    glEnd();
    glPointSize(2.2f);
    for (int i = 0; i < 42; ++i)
    {
        const Vec3& s = g_stars[(i * 57) % g_stars.size()];
        glPushMatrix();
        glTranslatef(g_player.pos.x + s.x, g_player.pos.y + s.y, s.z);
        glColor4f(1.0f, .95f, .72f, .65f);
        sphere(.11f + (i % 3) * .045f);
        glPopMatrix();
    }
    glPushMatrix(); glTranslatef(g_player.pos.x-82, g_player.pos.y+150, 76); glColor4f(.42f,.18f,.82f,.85f); sphere(8.5f); glPopMatrix();
    glPushMatrix(); glTranslatef(g_player.pos.x-82, g_player.pos.y+150, 76); glRotatef(90, 1, 0, 0); glColor4f(.85f,.68f,1.0f,.7f); cylinder(9.7f,.12f); glPopMatrix();
    glEnable(GL_LIGHTING);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FOG);
    glDisable(GL_BLEND);

    setMaterial(.055f,.022f,.085f);
    for (float y = -15.0f; y < WORLD_MAX_Y; y += 5.0f)
    {
        glBegin(GL_QUAD_STRIP);
        for (float x = -60.0f; x <= 60.0f; x += 5.0f)
        {
            float h0 = terrainHeight(x, y);
            float h1 = terrainHeight(x, y + 5.0f);
            float c = .75f + .25f * std::sin(x * .11f + y * .07f);
            glNormal3f(0,0,1);
            glColor3f(.045f * c, .018f * c, .075f * c);
            glVertex3f(x,y,h0);
            glColor3f(.065f * c, .026f * c, .10f * c);
            glVertex3f(x,y+5.0f,h1);
        }
        glEnd();
    }

    glDisable(GL_LIGHTING);
    glColor3f(.20f,.09f,.28f);
    glBegin(GL_LINES);
    for (int x=-60; x<=60; x+=5) { glVertex3f((float)x,-15,.08f); glVertex3f((float)x,WORLD_MAX_Y,.08f); }
    for (int y=-10; y<=int(WORLD_MAX_Y); y+=5) { glVertex3f(-60,(float)y,.08f); glVertex3f(60,(float)y,.08f); }
    glEnd();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glPointSize(2.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < 360; ++i)
    {
        float x = std::sin(float(i) * 12.9898f) * 55.0f;
        float y = g_player.pos.y - 34.0f + std::fmod(float(i) * 7.63f, 86.0f);
        if (y < -12.0f || y > WORLD_MAX_Y - 8.0f) continue;
        float z = terrainHeight(x, y) + .22f + std::sin(tsec * 2.0f + i) * .08f;
        float glow = .55f + .25f * std::sin(tsec * 3.0f + float(i));
        glColor4f(.28f, .88f, 1.0f, glow);
        glVertex3f(x, y, z);
    }
    glEnd();
    glPointSize(2.2f);
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);

    setMaterial(.16f,.07f,.24f);
    for (int y = 0; y <= 180; y += 12)
    {
        glPushMatrix(); glTranslatef(0, (float)y, .05f); cube(14, 9, .1f); glPopMatrix();
    }

    for (const Decoration& d : g_decor)
    {
        if (std::abs(d.pos.x) < 9 && d.pos.y > -3 && d.pos.y < SHIP_LANDING_Y) continue;
        float pulse = 1.0f + std::sin(tsec * 2.1f + d.pos.x * .07f + d.pos.y * .05f) * .12f;
        glPushMatrix(); glTranslatef(d.pos.x,d.pos.y,.35f + terrainHeight(d.pos.x,d.pos.y));
        if (d.type == 0) { setMaterial(.22f,.18f,.28f); cone(d.s*.45f,d.s*2.0f); }
        else if (d.type == 1) { setMaterial(.0f,.9f,.45f,.28f); sphere(d.s*.22f*pulse); }
        else if (d.type == 2) { setMaterial(.18f,.12f,.24f); cube(d.s*.8f,d.s*.55f,d.s*.55f); }
        else if (d.type == 3) { setMaterial(.35f,.26f,.44f); cylinder(d.s*.2f,d.s*2.3f); }
        else if (d.type == 4) { setMaterial(.05f,.75f,1,.35f); cone(d.s*.22f*pulse,d.s*1.2f); }
        else { setMaterial(.28f,.08f,.1f); cube(d.s*.55f,d.s*.55f,d.s*.25f); }
        glPopMatrix();
    }

    setMaterial(.7f,.05f,.04f,.08f);
    glPushMatrix(); glTranslatef(0,128,.04f); cube(18,42,.08f); glPopMatrix();
    glPushMatrix(); glTranslatef(0,199,.04f); cube(22,54,.08f); glPopMatrix();
    glDisable(GL_LIGHTING);
    glColor3f(1.0f,.08f,.16f);
    glBegin(GL_LINES);
    for (int i = 0; i < 34; ++i)
    {
        float x = -8.5f + float(i % 7) * 2.8f + std::sin(i * 3.1f) * .6f;
        float y = 111.0f + float(i) * 3.0f;
        glVertex3f(x, y, .16f);
        glVertex3f(x + std::sin(i * 1.7f) * 1.4f, y + 1.0f, .16f);
    }
    glEnd();
    glEnable(GL_LIGHTING);

    setMaterial(.1f,.55f,1,.35f);
    glPushMatrix(); glTranslatef(0,SHIP_LANDING_Y,6); cylinder(.9f,10); glPopMatrix();
}

static void drawDisc(float cx, float cy, float z, float radius, float r, float g, float b)
{
    glDisable(GL_LIGHTING);
    glColor3f(r,g,b);
    glBegin(GL_TRIANGLE_FAN);
    glVertex3f(cx, cy, z);
    for (int i = 0; i <= 64; ++i)
    {
        float a = i * 2.0f * PI / 64.0f;
        glVertex3f(cx + std::cos(a) * radius, cy + std::sin(a) * radius, z);
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

static void drawRing3D(float cx, float cy, float z, float radius, float r, float g, float b)
{
    glDisable(GL_LIGHTING);
    glColor3f(r,g,b);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 96; ++i)
    {
        float a = i * 2.0f * PI / 96.0f;
        glVertex3f(cx + std::cos(a) * radius, cy + std::sin(a) * radius, z);
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

static void drawCrystalCluster(float x, float y, float scale)
{
    const float tsec = float(std::clock()) / float(CLOCKS_PER_SEC);
    for (int i = 0; i < 5; ++i)
    {
        float a = i * 2.0f * PI / 5.0f;
        float px = x + std::cos(a) * scale * 0.75f;
        float py = y + std::sin(a) * scale * 0.75f;
        glPushMatrix();
        glTranslatef(px, py, 0.65f);
        glRotatef(tsec * 28.0f + i * 33.0f, 0, 0, 1);
        setMaterial(.02f,.82f,1.0f,.48f);
        cone(.35f * scale, 1.8f * scale);
        glPopMatrix();
    }
}

static void drawBeamSegment(const Vec3& a, const Vec3& b, bool aligned, float width)
{
    glLineWidth(width);
    glBegin(GL_LINES);
    if (aligned) glColor4f(.05f, .9f, 1.0f, .92f);
    else glColor4f(1.0f, .12f, .18f, .34f);
    glVertex3f(a.x, a.y, a.z);
    glVertex3f(b.x, b.y, b.z);
    glEnd();
    glLineWidth(1.0f);
}

static Vec3 beamMirrorWrongDirection(const BeamMirror& mirror)
{
    float angle = float(mirror.angleIndex) * PI * .25f;
    return Vec3(std::cos(angle), std::sin(angle), 0);
}

static void drawThirdGatePuzzle()
{
    const float tsec = float(std::clock()) / float(CLOCKS_PER_SEC);
    const Vec3 source{-22, 178, 2.5f};
    const Vec3 core{0, 207, 2.5f};

    drawDisc(0, 194, .2f, 29.0f, .035f, .025f, .09f);
    drawRing3D(0, 194, .36f, 29.0f, .08f, .75f, 1.0f);
    drawRing3D(0, 194, .42f, 20.0f, .72f, .05f, 1.0f);

    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glPointSize(3.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < 40; ++i)
    {
        float a = float(i) * 2.0f * PI / 40.0f + tsec * .8f;
        float radius = 1.4f + float(i % 5) * .42f;
        float z = 2.2f + std::sin(tsec * 2.1f + i) * .55f;
        glColor4f(.3f, .95f, 1.0f, .55f);
        glVertex3f(core.x + std::cos(a) * radius, core.y + std::sin(a) * radius, z);
    }
    glEnd();

    Vec3 beamPoints[5] = {
        source,
        g_beamMirrors.size() > 0 ? g_beamMirrors[0].pos + Vec3(0,0,1.65f) : Vec3(-14,184,2.85f),
        g_beamMirrors.size() > 1 ? g_beamMirrors[1].pos + Vec3(0,0,1.65f) : Vec3(14,193,2.85f),
        g_beamMirrors.size() > 2 ? g_beamMirrors[2].pos + Vec3(0,0,1.65f) : Vec3(0,201,2.85f),
        core
    };
    drawBeamSegment(beamPoints[0], beamPoints[1], true, 5.0f);
    bool alignedSoFar = true;
    for (size_t i = 0; i < g_beamMirrors.size(); ++i)
    {
        Vec3 from = beamPoints[i + 1];
        if (alignedSoFar && isCorrectBeamMirrorAngle(i))
        {
            drawBeamSegment(from, beamPoints[i + 2], true, 5.0f);
        }
        else if (alignedSoFar && !g_thirdGateOpen)
        {
            Vec3 wrongEnd = from + beamMirrorWrongDirection(g_beamMirrors[i]) * 8.0f;
            drawBeamSegment(from, wrongEnd, false, 3.0f);
            alignedSoFar = false;
        }
    }
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);

    for (size_t i = 0; i < g_beamMirrors.size(); ++i)
    {
        const BeamMirror& mirror = g_beamMirrors[i];
        const bool correct = isCorrectBeamMirrorAngle(i);
        Vec3 arrowDir = beamMirrorWrongDirection(mirror);
        if (correct && i + 2 < 5)
        {
            arrowDir = normalize2D(beamPoints[i + 2] - beamPoints[i + 1]);
        }
        const float pulse = 1.0f + std::sin(tsec * 4.0f + float(i)) * .08f;

        drawRing3D(mirror.pos.x, mirror.pos.y, .32f, 4.3f, correct ? .05f : .75f, correct ? .9f : .08f, 1.0f);
        glPushMatrix();
        glTranslatef(mirror.pos.x, mirror.pos.y, .9f);
        setMaterial(.12f, .10f, .18f);
        cylinder(.58f, 1.4f);
        glPopMatrix();

        glPushMatrix();
        glTranslatef(mirror.pos.x, mirror.pos.y, mirror.pos.z + .8f);
        glRotatef(float(mirror.angleIndex) * 45.0f + tsec * 12.0f, 0, 0, 1);
        setMaterial(correct ? .05f : .65f, correct ? .9f : .05f, 1.0f, .42f);
        cone(.52f * pulse, 2.1f * pulse);
        glPopMatrix();

        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glLineWidth(4.0f);
        glBegin(GL_LINES);
        glColor4f(correct ? .05f : 1.0f, correct ? .95f : .18f, correct ? 1.0f : .75f, .78f);
        glVertex3f(mirror.pos.x, mirror.pos.y, mirror.pos.z + 2.35f);
        glVertex3f(mirror.pos.x + arrowDir.x * 4.2f, mirror.pos.y + arrowDir.y * 4.2f, mirror.pos.z + 2.35f);
        glEnd();
        glLineWidth(2.0f);
        glBegin(GL_LINES);
        float arrowAngle = std::atan2(arrowDir.y, arrowDir.x);
        float left = arrowAngle + 2.55f;
        float right = arrowAngle - 2.55f;
        Vec3 tip = mirror.pos + arrowDir * 4.2f + Vec3(0,0,2.35f);
        glVertex3f(tip.x, tip.y, tip.z);
        glVertex3f(tip.x + std::cos(left) * .9f, tip.y + std::sin(left) * .9f, tip.z);
        glVertex3f(tip.x, tip.y, tip.z);
        glVertex3f(tip.x + std::cos(right) * .9f, tip.y + std::sin(right) * .9f, tip.z);
        glEnd();
        glLineWidth(1.0f);
        glDisable(GL_BLEND);
        glEnable(GL_LIGHTING);
    }

    glPushMatrix();
    glTranslatef(source.x, source.y, source.z);
    setMaterial(.05f, .75f, 1.0f, .42f);
    sphere(.7f + std::sin(tsec * 3.0f) * .08f);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(core.x, core.y, core.z);
    setMaterial(g_thirdGateOpen ? .05f : .65f, .9f, 1.0f, .48f);
    sphere(.95f + std::sin(tsec * 4.0f) * .08f);
    glPopMatrix();

    if (!g_thirdGateOpen)
    {
        setMaterial(.55f, .04f, .95f, .32f);
        glPushMatrix(); glTranslatef(0,207,3.2f); cube(30,.85f,6.4f); glPopMatrix();
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glLineWidth(2.0f);
        glBegin(GL_LINES);
        for (int i = 0; i < 10; ++i)
        {
            float x = -14.0f + i * 3.1f;
            glColor4f(.1f,.9f,1.0f,.65f);
            glVertex3f(x,206.5f,.7f);
            glVertex3f(-x,206.5f,6.2f);
        }
        glEnd();
        glLineWidth(1.0f);
        glDisable(GL_BLEND);
        glEnable(GL_LIGHTING);
    }
    else
    {
        drawRing3D(0, 207, .7f, 10.0f + std::sin(tsec * 3.0f), .05f, .9f, 1.0f);
        drawRing3D(0, 207, .9f, 15.0f + std::cos(tsec * 2.0f), .85f, .08f, 1.0f);
    }
}

static void drawLandmarks()
{
    const float tsec = float(std::clock()) / float(CLOCKS_PER_SEC);

    // Crash site: broken ship fragments, emergency blue core, and smoke.
    drawDisc(0, -4.5f, 0.14f, 8.2f, .08f, .035f, .12f);
    for (int i = 0; i < 4; ++i)
    {
        float side = i < 2 ? -1.0f : 1.0f;
        glPushMatrix();
        glTranslatef(side * (4.0f + i), -7.0f + i * 2.0f, .65f);
        glRotatef(20.0f + i * 38.0f, 0, 0, 1);
        setMaterial(.18f,.20f,.27f);
        cube(3.8f, .55f, .55f);
        glPopMatrix();
    }
    glPushMatrix(); glTranslatef(-2.5f,-3.5f,1.0f); setMaterial(.0f,.8f,1.0f,.45f); sphere(.5f + std::sin(tsec*3.0f)*.08f); glPopMatrix();
    for (int i = 0; i < 5; ++i)
    {
        glPushMatrix();
        glTranslatef(-4.0f + i * 1.9f, -8.0f + std::sin(tsec + i) * .7f, 2.2f + i*.45f);
        setMaterial(.22f,.18f,.28f,.04f);
        sphere(.38f + i*.06f);
        glPopMatrix();
    }

    // Crystal field landmark clusters on both sides.
    drawCrystalCluster(-20, 42, 1.35f);
    drawCrystalCluster(20, 48, 1.45f);
    drawCrystalCluster(-18, 58, 1.15f);
    drawCrystalCluster(18, 68, 1.25f);

    // Merchant safe area appears just beyond Gate 3, at the start of the boss approach.
    if (g_thirdGateOpen)
    {
        drawDisc(-20, 220, 0.18f, 6.6f, .10f, .11f, .13f);
        drawRing3D(-20, 220, .32f, 6.6f, .1f, .9f, .65f);
        for (float sx : {-25.0f, -15.0f})
        {
            glPushMatrix(); glTranslatef(sx,220,1.7f); setMaterial(.95f,.65f,.12f,.32f); cylinder(.32f,3.4f); glPopMatrix();
            glPushMatrix(); glTranslatef(sx,220,3.65f); setMaterial(.1f,1.0f,.72f,.42f); sphere(.45f); glPopMatrix();
        }
    }

    // First/Titan gate area: dramatic ground rings under the now-spread corruption pillars.
    drawRing3D(-18, 126, .26f, 6.5f, .85f, .05f, 1.0f);
    drawRing3D(18, 144, .26f, 6.5f, .85f, .05f, 1.0f);
    drawRing3D(-6, 160, .26f, 6.5f, .85f, .05f, 1.0f);
    drawRing3D(0, 158, .28f, 14.0f, .65f, .02f, .95f);

    // Boss arena: a much larger corrupted basin with ridges, broken rocks, and a ship path beyond it.
    drawDisc(0, BOSS_ARENA_CENTER_Y, .16f, 54.0f, .13f, .01f, .055f);
    drawRing3D(0, BOSS_ARENA_CENTER_Y, .34f, 54.0f, .9f, .04f, .28f);
    drawRing3D(0, BOSS_ARENA_CENTER_Y, .38f, 38.0f, .55f, .04f, 1.0f);
    drawRing3D(0, BOSS_ARENA_CENTER_Y, .42f, 22.0f, .9f, .08f, .55f);
    for (int i = 0; i < 34; ++i)
    {
        float a = i * 2.0f * PI / 34.0f;
        glPushMatrix();
        glTranslatef(std::cos(a)*56.5f, BOSS_ARENA_CENTER_Y + std::sin(a)*56.5f, 1.0f);
        glRotatef(a * 180.0f / PI, 0,0,1);
        setMaterial(.25f,.02f,.16f,.08f);
        cone(.65f + float(i % 3) * .12f,3.2f + float(i % 4) * .55f);
        glPopMatrix();
    }
    for (float side : {-1.0f, 1.0f})
    {
        for (int i = 0; i < 9; ++i)
        {
            float y = 228.0f + float(i) * 10.5f;
            glPushMatrix();
            glTranslatef(side * (34.0f + float(i % 3) * 5.5f), y, 1.0f);
            glRotatef(side * (18.0f + i * 7.0f), 0, 0, 1);
            setMaterial(.20f,.10f,.24f);
            cube(8.0f + float(i % 2) * 3.0f, 3.0f, 2.0f + float(i % 4) * .35f);
            glPopMatrix();
        }
    }
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    for (int i = 0; i < 36; ++i)
    {
        float x = -28.0f + float(i % 9) * 7.0f;
        float y = 235.0f + float(i / 9) * 18.0f + std::sin(float(i)) * 3.0f;
        glColor4f(.85f, .05f, 1.0f, .32f);
        glVertex3f(x, y, .35f);
        glVertex3f(x + std::sin(float(i) * 1.7f) * 3.5f, y + 6.0f, .35f);
    }
    glEnd();
    glLineWidth(1.0f);
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
    if (g_boss.enraged)
    {
        drawRing3D(g_boss.pos.x, g_boss.pos.y, .58f, 7.0f + std::sin(tsec*8.0f)*1.2f, 1.0f, .08f, .55f);
        drawRing3D(g_boss.pos.x, g_boss.pos.y, .62f, 12.0f + std::cos(tsec*5.0f)*1.8f, .85f, .02f, 1.0f);
    }

    // Ship landing pad with stronger beacon rings.
    drawDisc(0, SHIP_LANDING_Y, .18f, 13.5f, .03f, .10f, .16f);
    drawRing3D(0, SHIP_LANDING_Y, .4f, 13.5f, .0f, .85f, 1.0f);
    drawRing3D(0, SHIP_LANDING_Y, .45f, 8.0f, .55f, .9f, 1.0f);
}

static void drawNavigationAids()
{
    Vec3 ship(0, SHIP_LANDING_Y, 2);
    Vec3 toShip = ship - g_player.pos;
    Vec3 dir = normalize2D(toShip);
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glLineWidth(3.0f);
    glBegin(GL_LINES);
    glColor4f(0.0f, 0.85f, 1.0f, 0.55f);
    glVertex3f(g_player.pos.x, g_player.pos.y, 2.2f);
    glVertex3f(g_player.pos.x + dir.x * 10.0f, g_player.pos.y + dir.y * 10.0f, 3.2f);
    glEnd();
    glLineWidth(1.0f);
    for (int i = 1; i <= 6; ++i)
    {
        Vec3 p = g_player.pos + dir * (float(i) * 5.0f);
        glPushMatrix();
        glTranslatef(p.x, p.y, 0.18f);
        glRotatef(std::atan2(dir.y, dir.x) * 180.0f / PI - 90.0f, 0, 0, 1);
        glColor4f(0.0f, 0.9f, 1.0f, 0.28f);
        glBegin(GL_TRIANGLES);
        glVertex3f(0, 1.0f, 0);
        glVertex3f(-0.55f, -0.45f, 0);
        glVertex3f(0.55f, -0.45f, 0);
        glEnd();
        glPopMatrix();
    }
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

static void drawCrystalsCellsGateShip()
{
    const float tsec = float(std::clock()) / float(CLOCKS_PER_SEC);
    for (const Crystal& c : g_crystals) if (c.alive)
    {
        float pulse = 1.0f + std::sin(tsec * 3.2f + c.pos.x) * .16f;
        glPushMatrix(); glTranslatef(c.pos.x,c.pos.y,c.pos.z); glRotatef(tsec * 55.0f,0,0,1);
        setMaterial(.02f,.85f,1,.45f); cone(.55f*pulse,1.6f*pulse); glPopMatrix();
        glPushMatrix(); glTranslatef(c.pos.x,c.pos.y,c.pos.z+.9f); setMaterial(.42f,.95f,1,.28f); sphere(.22f*pulse); glPopMatrix();
    }
    for (const PowerCell& c : g_cells) if (!c.collected)
    {
        glPushMatrix(); glTranslatef(c.pos.x,c.pos.y,c.pos.z + std::sin(tsec*2.3f)*.18f); glRotatef(tsec*70,0,0,1);
        setMaterial(1,.82f,.05f,.55f); sphere(.55f);
        glPushMatrix(); glRotatef(90,1,0,0); cylinder(.72f,.06f); glPopMatrix();
        glPopMatrix();
    }
    if (!g_gateOpen)
    {
        setMaterial(.1f,.45f,1,.25f);
        glPushMatrix(); glTranslatef(0,105,2.5f); cube(14,.6f,5); glPopMatrix();
    }
    if (!g_secondGateOpen)
    {
        setMaterial(.75f,.06f,.95f,.28f);
        glPushMatrix(); glTranslatef(0,168,3.0f); cube(18,.75f,6); glPopMatrix();
        glPushMatrix(); glTranslatef(-9.7f,168,2.4f); cylinder(.6f,4.8f); glPopMatrix();
        glPushMatrix(); glTranslatef(9.7f,168,2.4f); cylinder(.6f,4.8f); glPopMatrix();
        glDisable(GL_LIGHTING);
        glColor3f(1.0f,.22f,1.0f);
        glBegin(GL_LINES);
        for (int i = 0; i < 8; ++i)
        {
            float x = -8.0f + i * 2.3f;
            glVertex3f(x,167.55f,.5f);
            glVertex3f(-x,167.55f,5.8f);
        }
        glEnd();
        glEnable(GL_LIGHTING);
    }
    for (const GatePillar& p : g_gatePillars) if (p.alive)
    {
        float pulse = 1.0f + std::sin(tsec * 3.8f + p.pos.x) * .08f;
        glPushMatrix();
        glTranslatef(p.pos.x, p.pos.y, p.pos.z);
        setMaterial(.18f,.02f,.28f,.12f);
        cylinder(.82f * pulse,4.2f);
        glPushMatrix(); glTranslatef(0,0,2.4f); setMaterial(.95f,.05f,1.0f,.38f); sphere(.55f * pulse); glPopMatrix();
        for (int i = 0; i < 5; ++i)
        {
            float a = i * 2.0f * PI / 5.0f + tsec;
            glPushMatrix();
            glTranslatef(std::cos(a) * .95f, std::sin(a) * .95f, .55f + i * .55f);
            glRotatef(a * 70.0f, 0,0,1);
            setMaterial(.75f,.05f,1.0f,.22f);
            cone(.11f,.55f);
            glPopMatrix();
        }
        glPopMatrix();

        glDisable(GL_LIGHTING);
        glColor3f(1.0f,.15f,1.0f);
        glBegin(GL_LINES);
        glVertex3f(p.pos.x - 1.15f, p.pos.y, 6.15f);
        glVertex3f(p.pos.x - 1.15f + 2.3f * (p.health / p.maxHealth), p.pos.y, 6.15f);
        glEnd();
        glEnable(GL_LIGHTING);
    }
    if (g_thirdGateOpen)
    {
        glPushMatrix();
        glTranslatef(-20,220,1.2f);
        setMaterial(.75f,.42f,.14f); cylinder(.55f,2.0f);
        glPushMatrix(); glTranslatef(0,0,1.3f); setMaterial(.1f,.9f,.75f,.2f); sphere(.45f); glPopMatrix();
        glPushMatrix(); glTranslatef(.9f,.5f,.4f); setMaterial(1,.75f,.08f,.4f); sphere(.25f); glPopMatrix();
        glPopMatrix();
    }

    glPushMatrix();
    glTranslatef(0,SHIP_LANDING_Y,2.0f);
    setMaterial(.28f,.34f,.46f); cylinder(1.2f,5.5f);
    glPushMatrix(); glTranslatef(0,0,3.0f); setMaterial(.1f,.7f,1,.25f); sphere(1.25f); glPopMatrix();
    glPushMatrix(); glTranslatef(0,-1.8f,-.4f); setMaterial(.08f,.16f,.28f); cube(.4f,3.4f,1.2f); glPopMatrix();
    glPushMatrix(); glTranslatef(0,1.8f,-.4f); setMaterial(.08f,.16f,.28f); cube(.4f,3.4f,1.2f); glPopMatrix();
    glPushMatrix(); glTranslatef(0,0,-3.0f); setMaterial(.0f,.9f,1,.55f); sphere(.9f); glPopMatrix();
    glPopMatrix();

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    float beamPulse = .35f + .18f * std::sin(tsec * 2.0f);
    glColor4f(.0f,.85f,1.0f,beamPulse);
    glBegin(GL_QUADS);
    glVertex3f(-.75f,SHIP_LANDING_Y,2.5f); glVertex3f(.75f,SHIP_LANDING_Y,2.5f); glVertex3f(.32f,SHIP_LANDING_Y,70.0f); glVertex3f(-.32f,SHIP_LANDING_Y,70.0f);
    glVertex3f(0,SHIP_LANDING_Y-.75f,2.5f); glVertex3f(0,SHIP_LANDING_Y+.75f,2.5f); glVertex3f(0,SHIP_LANDING_Y+.32f,70.0f); glVertex3f(0,SHIP_LANDING_Y-.32f,70.0f);
    glEnd();
    for (int i = 0; i < 3; ++i)
    {
        float z = 7.0f + i * 5.0f + std::fmod(tsec * 5.0f, 5.0f);
        glPushMatrix();
        glTranslatef(0,SHIP_LANDING_Y,z);
        glScalef(1.8f + i*.45f,1.8f + i*.45f,1);
        glBegin(GL_LINE_LOOP);
        for (int j = 0; j < 48; ++j)
        {
            float a = j * 2.0f * PI / 48.0f;
            glVertex3f(std::cos(a),std::sin(a),0);
        }
        glEnd();
        glPopMatrix();
    }
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

static void drawEnemyHealthBars()
{
    // Enemy health bars intentionally disabled: they clutter the view.
}

static void drawProjectilesParticles()
{
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (const Bullet& b : g_bullets)
    {
        glPushMatrix(); glTranslatef(b.pos.x,b.pos.y,b.pos.z);
        setMaterial(b.fromBoss ? 1.f : .05f, b.fromBoss ? .12f : .85f, b.fromBoss ? .25f : 1.f, .5f);
        sphere(b.radius);
        glPopMatrix();
    }
    glDisable(GL_LIGHTING);
    for (const Particle& p : g_particles)
    {
        glColor4f(p.r, p.g, p.b, std::clamp(p.life, .08f, 1.0f));
        glPushMatrix(); glTranslatef(p.pos.x,p.pos.y,p.pos.z); cube(p.size,p.size,p.size); glPopMatrix();
    }
    if (g_player.dashSkill && g_player.dashCooldown > 0.55f)
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glColor4f(0.0f, 0.9f, 1.0f, 0.35f);
        glPushMatrix();
        glTranslatef(g_player.pos.x, g_player.pos.y, 0.12f);
        glScalef(2.8f, 2.8f, 1.0f);
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < 36; ++i)
        {
            float a = i * 2.0f * PI / 36.0f;
            glVertex3f(std::cos(a), std::sin(a), 0.0f);
        }
        glEnd();
        glPopMatrix();
    }
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

static void shoot()
{
    if (g_player.fireCooldown > 0) return;
    float dmg = g_player.damage;
    float cd = 0.22f;
    if (g_player.weapon == WeaponType::Plasma || g_player.plasmaSkill) { dmg += 24; cd = 0.14f; }
    if (g_player.weapon == WeaponType::ArcCannon) { dmg += 34; cd = 0.42f; }
    if (g_player.damageSkill) dmg += 16;
    float rad = g_player.weapon == WeaponType::ArcCannon ? .48f : ((g_player.weapon == WeaponType::Plasma || g_player.plasmaSkill) ? .34f : .26f);
    g_player.yaw = g_cameraYaw;
    float yaw = g_cameraYaw * PI / 180.0f;
    Vec3 dir(std::cos(yaw), std::sin(yaw), 0);
    Vec3 muzzle = g_player.pos + dir * 1.35f + Vec3(0,0,.68f);
    g_bullets.push_back({muzzle, dir, dmg, 2.0f, rad, false});
    if (g_player.weapon == WeaponType::ArcCannon) addParticles(muzzle, .1f, .75f, 1.0f, 18, 2.8f);
    else if (g_player.weapon == WeaponType::Plasma || g_player.plasmaSkill) addParticles(muzzle, .05f, .9f, 1.0f, 12, 2.2f);
    else addParticles(muzzle, 1.0f, .75f, .25f, 8, 1.6f);
    g_player.fireCooldown = cd;
}

static bool tryDash(const Vec3& preferredDir)
{
    if (!g_player.dashSkill)
    {
        showSubtitle("Dash is locked. Open skill tree with K and unlock Dash Upgrade.", 1.5f);
        return false;
    }
    if (g_player.dashCooldown > 0)
    {
        return false;
    }

    float camRad = g_cameraYaw * PI / 180.0f;
    Vec3 fallback(std::cos(camRad), std::sin(camRad), 0);
    Vec3 dir = length2D(preferredDir) > 0.01f ? normalize2D(preferredDir) : fallback;
    g_player.yaw = std::atan2(dir.y, dir.x) * 180.0f / PI;

    Vec3 start = g_player.pos;
    g_player.pos += dir * 12.5f;
    g_player.pos.x = std::clamp(g_player.pos.x, -55.0f, 55.0f);
    g_player.pos.y = std::clamp(g_player.pos.y, -8.0f, PLAYER_MAX_Y);
    if (!g_gateOpen && g_player.pos.y > 103)
    {
        g_player.pos.y = 103;
    }
    if (!g_secondGateOpen && g_player.pos.y > 166)
    {
        g_player.pos.y = 166;
    }
    if (!g_thirdGateOpen && g_player.pos.y > 203.0f)
    {
        g_player.pos.y = 203.0f;
    }

    g_player.dashCooldown = 0.85f;
    for (int i = 0; i < 5; ++i)
    {
        Vec3 p = start + dir * (float(i) * 2.4f);
        addParticles(p, .0f, .85f, 1.0f, 14, 3.6f);
    }
    showSubtitle("Dash burst engaged.", 0.9f);
    return true;
}

static void grenade()
{
    if (g_player.grenades <= 0) { showSubtitle("No grenades left."); return; }
    --g_player.grenades;
    float yaw = g_cameraYaw * PI / 180.0f;
    Vec3 p = g_player.pos + Vec3(std::cos(yaw), std::sin(yaw), 0) * 7.0f;
    addParticles(p + Vec3(0,0,1), 1, .45f, .05f, 55, 4.0f);
    g_cameraShake = std::max(g_cameraShake, .55f);
    for (Enemy& e : g_enemies) if (e.alive && dist2D(e.pos,p) < 7.0f)
    {
        e.health -= 95;
        if (e.health <= 0) { e.alive = false; awardEnemyKill(e.type); }
    }
    for (GatePillar& pillar : g_gatePillars) if (pillar.alive && dist2D(pillar.pos,p) < 7.0f)
    {
        pillar.health -= 150;
        addParticles(pillar.pos + Vec3(0,0,2.2f), .85f,.05f,1.0f,32,3.2f);
        if (pillar.health <= 0)
        {
            pillar.alive = false;
            g_player.score += scaledScore(260);
            addParticles(pillar.pos + Vec3(0,0,2.0f), 1.0f,.12f,1.0f,70,4.6f);
            addFloatingText(pillar.pos + Vec3(0,0,4.8f), "PILLAR DESTROYED", 1.0f, .1f, 1.0f, 2.2f);
            showSubtitle("Corruption pillar destroyed. Gate lock weakening.", 3);
        }
    }
    if (g_boss.alive && dist2D(g_boss.pos,p) < 8.5f) g_boss.health -= g_player.bossHunter ? 120 : 85;
}

static void interact()
{
    for (BeamMirror& mirror : g_beamMirrors)
    {
        if (!g_thirdGateOpen && dist2D(g_player.pos, mirror.pos) < 4.0f)
        {
            mirror.angleIndex = (mirror.angleIndex + 1) % 8;
            addParticles(mirror.pos + Vec3(0,0,1.4f), .05f, .85f, 1.0f, 42, 3.0f);
            addFloatingText(mirror.pos + Vec3(0,0,3.0f), "ROTATED", .05f, .9f, 1.0f, 1.3f);
            showSubtitle("Mirror rotated. Align the cosmic beam.", 2.5f);
            checkThirdGatePuzzle();
            return;
        }
    }

    if (g_thirdGateOpen && dist2D(g_player.pos, {-20,220,0}) < 5.5f)
    {
        g_shopOpen = !g_shopOpen; g_skillOpen = false;
        showSubtitle("Merchant: I sell power, not problems. Use number keys to buy.", 5);
        return;
    }
    for (PowerCell& c : g_cells)
    {
        if (!c.collected && dist2D(g_player.pos,c.pos) < 3.0f)
        {
            c.collected = true; ++g_cellsCollected; g_player.score += scaledScore(150);
            showSubtitle("Power cell collected. Gate charge: " + std::to_string(g_cellsCollected) + "/3");
            addFloatingText(c.pos + Vec3(0,0,2.0f), "+Power Cell", 1.0f, .85f, .05f, 2.0f);
            if (g_cellsCollected >= 3) { g_gateOpen = true; addFloatingText({0,105,4}, "GATE OPENED", .2f, .9f, 1.0f, 2.6f); showSubtitle("The power-cell gate opens. The corrupted valley is ahead.", 5); }
            return;
        }
    }
}

static int skillCost(int n)
{
    const int costs[5] = {4, 5, 5, 6, 9};
    return (n >= 1 && n <= 5) ? costs[n - 1] : 999;
}

static void buy(int n)
{
    if (g_shopOpen)
    {
        const int cost[6] = {25,30,35,130,90,80};
        if (g_player.currency < cost[n-1]) { showSubtitle("Merchant: Not enough crystal shards."); return; }
        g_player.currency -= cost[n-1];
        if (n==1) ++g_player.healthPotions;
        if (n==2) ++g_player.shieldPotions;
        if (n==3) ++g_player.grenades;
        if (n==4) g_player.weapon = WeaponType::ArcCannon;
        if (n==5) g_player.damage += 8;
        if (n==6) g_player.speed += 1.5f;
        addFloatingText(g_player.pos + Vec3(0,0,2.8f), "PURCHASED", .1f, 1.0f, .7f, 1.6f);
        showSubtitle("Purchased supply upgrade.");
    }
    else if (g_skillOpen)
    {
        int cost = skillCost(n);
        if (g_player.skillPoints < cost) { showSubtitle("Not enough skill points."); return; }
        if (n==1 && !g_player.damageSkill) { g_player.damageSkill=true; g_player.damage += 16; addParticles(g_player.pos,1,.25f,.05f,30,3); showSubtitle("Weapon Damage I installed: shots hit much harder."); }
        else if (n==2 && !g_player.plasmaSkill) { g_player.plasmaSkill=true; g_player.weapon=WeaponType::Plasma; addParticles(g_player.pos,.05f,.8f,1,40,3.5f); showSubtitle("Plasma Rifle installed: faster, larger energy shots."); }
        else if (n==3 && !g_player.shieldSkill) { g_player.shieldSkill=true; g_player.maxShield += 100; g_player.shield = g_player.maxShield; addParticles(g_player.pos,.05f,.45f,1,45,3); showSubtitle("Shield Capacity installed: max shield increased and refilled."); }
        else if (n==4 && !g_player.dashSkill) { g_player.dashSkill=true; g_player.speed += 1.2f; addParticles(g_player.pos,.0f,.9f,1,55,4); showSubtitle("Dash Upgrade installed: right-click for a burst dash."); }
        else if (n==5 && !g_player.bossHunter) { g_player.bossHunter=true; g_player.damage += 8; addParticles(g_player.pos,1,.05f,.35f,50,4); showSubtitle("Boss Hunter installed: boss damage greatly increased."); }
        else { showSubtitle("Skill already unlocked."); return; }
        g_player.skillPoints -= cost;
    }
}

static void keyDown(unsigned char key)
{
    if (key >= 'A' && key <= 'Z') key = char(key - 'A' + 'a');
    g_keys[key] = true;
    if (key == 27) std::exit(0);
    if (key == 'r') { resetGame(); return; }
    if (g_state == GameState::Start)
    {
        if (key >= '1' && key <= '3')
        {
            g_difficulty = key == '1' ? Difficulty::Easy : (key == '3' ? Difficulty::Hard : Difficulty::Medium);
            resetGame();
            showSubtitle(std::string("Difficulty set to ") + difficultyName() + ". Press ENTER to start.", 3);
            return;
        }
        if (key == 13) { g_state = GameState::Playing; showSubtitle("Robot: Atmosphere impossible. Stars above, poison below.", 5); return; }
    }
    if (g_state != GameState::Playing) return;
    if (key == 'h' && g_player.healthPotions > 0) { --g_player.healthPotions; g_player.health = std::min(g_player.maxHealth, g_player.health + 55); }
    if (key == 'j' && g_player.shieldPotions > 0) { --g_player.shieldPotions; g_player.shield = std::min(g_player.maxShield, g_player.shield + 60); }
    if (key == 'g') grenade();
    if (key == 'e') interact();
    if (key == 'k') { g_skillOpen = !g_skillOpen; g_shopOpen = false; showSubtitle("Skill tree opened. Use 1-5."); }
    if (key >= '1' && key <= '6') buy(key - '0');
}

static void keyUp(unsigned char key)
{
    if (key >= 'A' && key <= 'Z') key = char(key - 'A' + 'a');
    g_keys[key] = false;
}

static void updateGame(float dt)
{
    if (g_subtitleTimer > 0) g_subtitleTimer -= dt;
    if (g_state != GameState::Playing) return;

    g_scoreTimer += dt;
    if (g_scoreTimer > 1.0f) { g_scoreTimer = 0; g_player.score += scaledScore(10); }
    g_player.fireCooldown = std::max(0.0f, g_player.fireCooldown - dt);
    g_player.dashCooldown = std::max(0.0f, g_player.dashCooldown - dt);
    g_cameraShake = std::max(0.0f, g_cameraShake - dt * 1.8f);
    g_areaTitleTimer = std::max(0.0f, g_areaTitleTimer - dt);
    g_bossIntroTimer = std::max(0.0f, g_bossIntroTimer - dt);

    int newArea = areaIndexFromY(g_player.pos.y);
    if (newArea != g_areaIndex)
    {
        triggerAreaTitle(newArea);
    }

    for (FloatingText& ft : g_floatingTexts)
    {
        ft.life -= dt;
        ft.pos.z += 1.15f * dt;
    }
    g_floatingTexts.erase(std::remove_if(g_floatingTexts.begin(), g_floatingTexts.end(), [](const FloatingText& ft){ return ft.life <= 0; }), g_floatingTexts.end());
#ifdef _WIN32
    g_mouseShoot = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    const bool physicalRightDash = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    if (physicalRightDash && !g_rightMouseDashDown)
    {
        tryDash(Vec3());
    }
    g_rightMouseDashDown = physicalRightDash;
#endif

    float camRad = g_cameraYaw * PI / 180.0f;
    Vec3 forward(std::cos(camRad), std::sin(camRad), 0);
    Vec3 right(forward.y, -forward.x, 0);
    Vec3 move;
    if (g_keys['w'] || g_special[0]) move += forward;
    if (g_keys['s'] || g_special[1]) move += forward * -1.0f;
    if (g_keys['a'] || g_special[2]) move += right * -1.0f;
    if (g_keys['d'] || g_special[3]) move += right;
    if (length2D(move) > 0)
    {
        move = normalize2D(move);
        g_player.yaw = std::atan2(move.y, move.x) * 180.0f / PI;
        float mult = 1.0f;
        g_player.pos += move * (g_player.speed * mult * dt);
        g_player.pos.x = std::clamp(g_player.pos.x, -55.0f, 55.0f);
        g_player.pos.y = std::clamp(g_player.pos.y, -8.0f, PLAYER_MAX_Y);
    }
    if (g_keys[' '] || g_mouseShoot) shoot();

    if (!g_gateOpen && g_player.pos.y > 103) { g_player.pos.y = 103; showSubtitle("Gate locked. Collect 3 glowing power cells with E."); }
    if (!g_secondGateOpen && g_player.pos.y > 166) { g_player.pos.y = 166; showSubtitle("Titan gate locked. Destroy the 3 large corruption pillars."); }
    if (!g_thirdGateOpen && g_player.pos.y > 203.0f)
    {
        g_player.pos.y = 203.0f;
        showSubtitle("Third gate locked. Align the cosmic beam mirrors.");
    }
    if (!g_secondGateOpen && activeGatePillars() == 0)
    {
        g_secondGateOpen = true;
        g_player.score += scaledScore(400);
        addParticles({0,168,3}, .85f,.05f,1.0f,80,4.0f);
        addFloatingText({0,168,5}, "TITAN GATE OPENED", .9f, .1f, 1.0f, 2.8f);
        showSubtitle("Titan gate opens. The final corrupted basin stretches ahead.", 5);
    }
    // Removed passive corrosive-ground damage so health only drops from real attacks/projectiles.

    for (Enemy& e : g_enemies) if (e.alive)
    {
        e.attackCooldown -= dt;
        Vec3 toPlayer = g_player.pos - e.pos;
        float d = length2D(toPlayer);
        Vec3 dir = normalize2D(toPlayer);
        // Balanced detection distances: larger than before, but still local so enemies do not chase from the whole map.
        float aggroRange = e.type == EnemyType::Dog ? 32.0f : (e.type == EnemyType::Alien ? 40.0f : 44.0f);
        if (d < aggroRange)
            e.pos += dir * e.speed * dt;
        else if (e.patrol)
        {
            e.patrolPhase += dt;
            e.pos.x = e.spawn.x + std::sin(e.patrolPhase) * 5.0f;
        }
        float hitRange = e.type == EnemyType::Dog ? 1.9f : (e.type == EnemyType::Alien ? 2.35f : 3.15f);
        if (d < hitRange && e.attackCooldown <= 0)
        {
            damagePlayer(e.damage);
            e.attackCooldown = e.type == EnemyType::Dog ? .82f : (e.type == EnemyType::Alien ? 1.22f : 1.65f);
            if (e.type == EnemyType::Giant) { addParticles(e.pos + Vec3(0,0,1.2f), .85f,.05f,.18f,20,2.5f); g_cameraShake = std::max(g_cameraShake,.22f); }
        }
    }

    if (g_boss.alive)
    {
        float bd = dist2D(g_boss.pos, g_player.pos);
        if (g_thirdGateOpen && bd < 33)
        {
            g_boss.active = true;
            if (!g_bossIntroShown)
            {
                g_bossIntroShown = true;
                g_bossIntroTimer = 3.5f;
                g_cameraShake = std::max(g_cameraShake, .75f);
                addParticles(g_boss.pos + Vec3(0,0,2.2f), 1.0f, .05f, .55f, 120, 5.0f);
                addFloatingText(g_boss.pos + Vec3(0,0,5.5f), "FINAL BOSS", 1.0f, .2f, .85f, 3.0f);
                showSubtitle("Boss: Little machine. You followed the beacon into my hunger.", 4);
            }
        }
        if (g_boss.active)
        {
            if (!g_boss.enraged && g_boss.health < g_boss.maxHealth * .4f)
            {
                g_boss.enraged = true;
                addParticles(g_boss.pos + Vec3(0,0,2), 1, .05f, .3f, 120, 5);
                addFloatingText(g_boss.pos + Vec3(0,0,5.5f), "BOSS ENRAGED", 1.0f, .15f, .65f, 2.6f);
                g_cameraShake = std::max(g_cameraShake, .85f);
                showSubtitle("Boss: Burn, spark. Feed the dark between the stars.", 5);
            }
            Vec3 dir = normalize2D(g_player.pos - g_boss.pos);
            g_boss.pos += dir * (g_boss.enraged ? 4.8f : 3.1f) * dt;
            g_boss.attackCooldown -= dt; g_boss.shockTimer -= dt; g_boss.projectileTimer -= dt; g_boss.chargeTimer -= dt;
            if (bd < 4.4f && g_boss.attackCooldown <= 0) { damagePlayer(g_boss.enraged ? 52 : 36); g_boss.attackCooldown = g_boss.enraged ? 0.9f : 1.08f; }
            if (g_boss.shockTimer <= 0) { if (bd < 12) damagePlayer(g_boss.enraged ? 50 : 34); addParticles(g_boss.pos, .9f,.05f,1,68,3.8f); g_cameraShake = std::max(g_cameraShake, .38f); g_boss.shockTimer = g_boss.enraged ? 3.8f : 4.7f; }
            if (g_boss.projectileTimer <= 0)
            {
                for (int i=-2;i<=2;++i)
                {
                    Vec3 d = normalize2D(Vec3(dir.x - i*.18f, dir.y + i*.18f,0));
                    g_bullets.push_back({g_boss.pos + Vec3(0,0,2), d, g_boss.enraged ? 33.0f : 24.0f, 4.2f, .44f, true});
                }
                g_boss.projectileTimer = g_boss.enraged ? 2.9f : 3.7f;
            }
            if (g_boss.chargeTimer <= 0) { g_boss.pos += dir * 12.0f; if (bd < 9) damagePlayer(g_boss.enraged ? 50 : 38); addParticles(g_boss.pos, .8f,.05f,1.0f,26,3.0f); g_cameraShake = std::max(g_cameraShake, .28f); g_boss.chargeTimer = g_boss.enraged ? 5.2f : 6.4f; }
        }
    }

    const float fxTime = float(std::clock()) / float(CLOCKS_PER_SEC);
    for (Bullet& b : g_bullets)
    {
        b.life -= dt;
        b.pos += b.dir * (b.fromBoss ? 18.0f : 34.0f) * dt;
        if (b.life > 0 && int((b.life + fxTime) * 40.0f) % 3 == 0)
            addParticles(b.pos, b.fromBoss ? 1.0f : .05f, b.fromBoss ? .08f : .8f, b.fromBoss ? .25f : 1.0f, 1, .7f);
        if (b.fromBoss && dist2D(b.pos, g_player.pos) < 1.5f) { damagePlayer(b.damage); b.life = 0; addParticles(b.pos,.9f,.05f,.2f,12,2); }
        if (!b.fromBoss)
        {
            for (Enemy& e : g_enemies) if (b.life > 0 && e.alive && dist2D(b.pos,e.pos) < (e.type == EnemyType::Dog ? 1.4f : (e.type == EnemyType::Alien ? 1.8f : 2.65f)))
            {
                e.health -= b.damage; b.life = 0; addParticles(b.pos,.2f,1,.35f,12,2);
                if (e.health <= 0) { e.alive=false; awardEnemyKill(e.type); }
            }
            for (Crystal& c : g_crystals) if (b.life > 0 && c.alive && dist2D(b.pos,c.pos) < 1.4f)
            {
                int shards = scaledReward(c.value);
                c.alive=false; b.life=0; g_player.currency += shards; g_player.score += scaledScore(c.value*4); addParticles(c.pos,.05f,.85f,1,30,3);
                addFloatingText(c.pos + Vec3(0,0,1.8f), "+" + std::to_string(shards) + " Shards", .05f, .9f, 1.0f, 1.9f);
                showSubtitle("Crystal shattered. Currency collected.");
            }
            for (GatePillar& p : g_gatePillars) if (b.life > 0 && p.alive && dist2D(b.pos,p.pos) < 2.05f)
            {
                p.health -= b.damage;
                b.life = 0;
                addParticles(b.pos,.85f,.05f,1.0f,14,2.2f);
                if (p.health <= 0)
                {
                    p.alive = false;
                    g_player.score += scaledScore(260);
                    addParticles(p.pos + Vec3(0,0,2.0f), 1.0f,.12f,1.0f,80,4.6f);
                    addFloatingText(p.pos + Vec3(0,0,4.8f), "PILLAR DESTROYED", 1.0f, .1f, 1.0f, 2.2f);
                    showSubtitle("Corruption pillar destroyed. Pillars left: " + std::to_string(activeGatePillars()), 4);
                }
            }
            if (b.life > 0 && g_boss.alive && g_boss.active && dist2D(b.pos,g_boss.pos) < 3.0f)
            {
                g_boss.health -= b.damage * (g_player.bossHunter ? 1.35f : 1.0f);
                b.life = 0; addParticles(b.pos,1,.08f,.3f,15,2.5f);
                if (g_boss.health <= 0)
                {
                    g_boss.alive=false;
                    g_player.score += scaledScore(750);
                    g_player.skillPoints += scaledSkillPoints(5);
                    g_cameraShake = std::max(g_cameraShake, 1.15f);
                    addParticles(g_boss.pos + Vec3(0,0,2.5f), 1.0f, .08f, .65f, 180, 6.5f);
                    addFloatingText(g_boss.pos + Vec3(0,0,6.0f), "SHIP PATH UNLOCKED", .1f, .9f, 1.0f, 3.0f);
                    showSubtitle("Ship path unlocked. Robot: Systems failing or not, I am leaving.", 6);
                }
            }
        }
    }
    g_bullets.erase(std::remove_if(g_bullets.begin(), g_bullets.end(), [](const Bullet& b){ return b.life <= 0; }), g_bullets.end());

    for (Particle& p : g_particles) { p.life -= dt; p.pos += p.vel * dt; p.vel.z -= 3.0f * dt; }
    g_particles.erase(std::remove_if(g_particles.begin(), g_particles.end(), [](const Particle& p){ return p.life <= 0; }), g_particles.end());

    if (g_player.pos.y < 7) showSubtitle("Crash site: reach the beacon through the corrupted valley.", 2);
    else if (g_player.pos.y > 34 && g_player.pos.y < 52) showSubtitle("Robot: These crystals hold charge. Break them for currency.", 2);
    else if (g_thirdGateOpen && g_player.pos.y > 214 && g_player.pos.y < 226 && g_player.pos.x < -14) showSubtitle("Merchant nearby. Press E to trade.", 2);
    else if (g_player.pos.y > 132 && g_player.pos.y < 164) showSubtitle("Robot: The Titan Gate is powered by three corrupt pillars. Destroy them.", 2);
    else if (g_player.pos.y > 170 && g_player.pos.y < 203 && !g_thirdGateOpen) showSubtitle("Align each mirror with E until the cosmic beam reaches the gate core.", 2);
    else if (g_player.pos.y > 203 && g_player.pos.y < 237 && g_thirdGateOpen) showSubtitle("The cosmic gate is open. Restock, then enter the larger boss basin.", 2);
    else if (g_player.pos.y > 237 && g_player.pos.y < BOSS_ARENA_CENTER_Y + 12.0f) showSubtitle("The guardian is ahead. Defeat it before reaching the ship.", 2);

    if (dist2D(g_player.pos, {0,SHIP_LANDING_Y,0}) < 5)
    {
        if (!g_boss.alive) { g_state = GameState::Win; showSubtitle("Mission complete. The ship is yours again.", 99); }
        else showSubtitle("The ship is close, but the final boss still blocks launch.", 4);
    }
}

static void drawText(float x, float y, const std::string& text)
{
    glRasterPos2f(x, y);
#if defined(ROBOTPLANET_USE_GLUT)
    for (char c : text) glutBitmapCharacter(GLUT_BITMAP_8_BY_13, c);
#else
    if (g_fontBase)
    {
        glListBase(g_fontBase);
        glCallLists((GLsizei)text.size(), GL_UNSIGNED_BYTE, text.c_str());
    }
#endif
}

static void rect(float x, float y, float w, float h, float r, float g, float b)
{
    glColor3f(r,g,b);
    glBegin(GL_QUADS); glVertex2f(x,y); glVertex2f(x+w,y); glVertex2f(x+w,y+h); glVertex2f(x,y+h); glEnd();
}

static void circle2D(float cx, float cy, float radius, float r, float g, float b)
{
    glColor3f(r,g,b);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= 60; ++i)
    {
        float a = i * 2.0f * PI / 60.0f;
        glVertex2f(cx + std::cos(a)*radius, cy + std::sin(a)*radius);
    }
    glEnd();
}

static void drawWorldText(const Vec3& p, const std::string& text)
{
    glRasterPos3f(p.x, p.y, p.z);
#if defined(ROBOTPLANET_USE_GLUT)
    for (char c : text) glutBitmapCharacter(GLUT_BITMAP_8_BY_13, c);
#else
    if (g_fontBase)
    {
        glListBase(g_fontBase);
        glCallLists((GLsizei)text.size(), GL_UNSIGNED_BYTE, text.c_str());
    }
#endif
}

static void drawFloatingTexts3D()
{
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    for (const FloatingText& ft : g_floatingTexts)
    {
        float alphaLike = std::clamp(ft.life / ft.maxLife, 0.15f, 1.0f);
        glColor3f(ft.r * alphaLike, ft.g * alphaLike, ft.b * alphaLike);
        drawWorldText(ft.pos, ft.text);
    }
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

#ifdef _WIN32
static void appendU16(std::vector<unsigned char>& data, uint16_t value)
{
    data.push_back((unsigned char)(value & 0xff));
    data.push_back((unsigned char)((value >> 8) & 0xff));
}

static void appendU32(std::vector<unsigned char>& data, uint32_t value)
{
    data.push_back((unsigned char)(value & 0xff));
    data.push_back((unsigned char)((value >> 8) & 0xff));
    data.push_back((unsigned char)((value >> 16) & 0xff));
    data.push_back((unsigned char)((value >> 24) & 0xff));
}

static void appendTag(std::vector<unsigned char>& data, const char* tag)
{
    for (int i = 0; i < 4; ++i) data.push_back((unsigned char)tag[i]);
}

static void startBackgroundMusic()
{
    if (!g_musicWav.empty()) return;

    const int sampleRate = 22050;
    const int channels = 2;
    const int seconds = 28;
    const int sampleCount = sampleRate * seconds;
    const int dataBytes = sampleCount * channels * 2;

    g_musicWav.reserve(44 + dataBytes);
    appendTag(g_musicWav, "RIFF");
    appendU32(g_musicWav, 36u + (uint32_t)dataBytes);
    appendTag(g_musicWav, "WAVE");
    appendTag(g_musicWav, "fmt ");
    appendU32(g_musicWav, 16);
    appendU16(g_musicWav, 1);
    appendU16(g_musicWav, (uint16_t)channels);
    appendU32(g_musicWav, sampleRate);
    appendU32(g_musicWav, sampleRate * channels * 2);
    appendU16(g_musicWav, (uint16_t)(channels * 2));
    appendU16(g_musicWav, 16);
    appendTag(g_musicWav, "data");
    appendU32(g_musicWav, (uint32_t)dataBytes);

    const float notes[] = {73.42f, 87.31f, 110.0f, 146.83f, 174.61f};
    for (int i = 0; i < sampleCount; ++i)
    {
        float t = float(i) / float(sampleRate);
        float fadeIn = std::min(1.0f, t / 3.0f);
        float fadeOut = std::min(1.0f, float(sampleCount - i) / float(sampleRate * 3));
        float envelope = std::min(fadeIn, fadeOut);
        float shimmer = 0.5f + 0.5f * std::sin(2.0f * PI * 0.045f * t);
        float left = 0.0f;
        float right = 0.0f;
        for (int n = 0; n < 5; ++n)
        {
            float drift = std::sin(t * (0.09f + n * 0.017f)) * 0.7f;
            float phase = 2.0f * PI * (notes[n] + drift) * t;
            float pad = std::sin(phase) * 0.55f + std::sin(phase * 2.0f) * 0.12f;
            float pan = -0.55f + float(n) * 0.275f;
            left += pad * (0.75f - pan * 0.25f);
            right += pad * (0.75f + pan * 0.25f);
        }
        float pulse = std::sin(2.0f * PI * 0.125f * t);
        float sparkle = std::sin(2.0f * PI * (440.0f + 18.0f * std::sin(t * .7f)) * t) * std::max(0.0f, pulse) * 0.055f;
        left = (left * 0.085f + sparkle) * envelope * (0.78f + shimmer * 0.22f);
        right = (right * 0.085f + sparkle * .75f) * envelope * (0.78f + shimmer * 0.22f);
        int16_t l = (int16_t)std::clamp(left * 32767.0f, -32767.0f, 32767.0f);
        int16_t r = (int16_t)std::clamp(right * 32767.0f, -32767.0f, 32767.0f);
        appendU16(g_musicWav, (uint16_t)l);
        appendU16(g_musicWav, (uint16_t)r);
    }

    PlaySoundA((LPCSTR)g_musicWav.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_LOOP);
}
#endif

static void drawCinematicStartScreen()
{
    const float tsec = float(std::clock()) / float(CLOCKS_PER_SEC);
    rect(0,0,(float)g_width,(float)g_height,.012f,.004f,.035f);
    for (int i = 0; i < 120; ++i)
    {
        float x = std::fmod(i * 83.1f + std::sin(tsec*.3f+i)*8.0f, float(g_width));
        float y = std::fmod(i * 47.7f + std::cos(tsec*.2f+i)*5.0f, float(g_height));
        rect(x,y,2.0f,2.0f,.75f,.82f,1.0f);
    }
    circle2D(g_width - 215.0f, g_height - 160.0f, 86.0f, .19f,.06f,.34f);
    circle2D(g_width - 238.0f, g_height - 184.0f, 28.0f, .36f,.12f,.62f);
    glColor3f(.05f,.85f,1.0f);
    glBegin(GL_LINES);
    glVertex2f(g_width - 215.0f, g_height - 70.0f); glVertex2f(g_width - 215.0f, 105.0f);
    glVertex2f(g_width - 235.0f, 105.0f); glVertex2f(g_width - 195.0f, 105.0f);
    glEnd();

    glPushMatrix();
    glTranslatef(240.0f, 305.0f, 0.0f);
    glRotatef(std::sin(tsec) * 6.0f, 0, 0, 1);
    rect(-24,-50,48,80,.42f,.55f,.72f);
    rect(-18,36,36,32,.62f,.75f,.9f);
    rect(-10,46,5,5,.0f,.9f,1.0f); rect(7,46,5,5,.0f,.9f,1.0f);
    rect(-50,-28,16,56,.22f,.30f,.42f); rect(34,-28,16,56,.22f,.30f,.42f);
    rect(-18,-98,12,44,.18f,.24f,.34f); rect(6,-98,12,44,.18f,.24f,.34f);
    rect(24,-10,50,8,.02f,.82f,1.0f);
    glPopMatrix();

    for (int i = 0; i < 5; ++i)
    {
        float x = 120.0f + i * 62.0f;
        float h = 45.0f + (i%3)*18.0f + std::sin(tsec*2+i)*5.0f;
        glColor3f(.02f,.82f,1.0f);
        glBegin(GL_TRIANGLES);
        glVertex2f(x,115.0f+h); glVertex2f(x-18.0f,115.0f); glVertex2f(x+18.0f,115.0f);
        glEnd();
    }

    rect(90,72,g_width-180,g_height-144,.018f,.010f,.055f);
    glColor3f(.88f,.78f,1.0f); drawText(130,g_height-165,"ROBOT PLANET: ESCAPE FROM THE CORRUPTED VALLEY");
    glColor3f(.65f,.90f,1.0f); drawText(130,g_height-205,"A damaged robot wakes under a poisoned alien sky.");
    drawText(130,g_height-230,"The only way home is through the corrupted valley.");
    glColor3f(1.0f,.86f,.42f); drawText(130,g_height-285,"Press ENTER to Start");
    char difficultyBuf[160];
    std::snprintf(difficultyBuf,sizeof(difficultyBuf),"Difficulty: %s   1 Easy | 2 Medium | 3 Hard", difficultyName());
    glColor3f(.1f,.9f,1.0f); drawText(130,g_height-310,difficultyBuf);
    glColor3f(.9f,.95f,1.0f); drawText(130,g_height-330,"W/A/S/D Move | Mouse/Arrow Aim | SPACE Shoot | E Interact | K Skills | R Restart");
    glColor3f(.1f,.9f,1.0f); drawText(130,92,"OpenGL C++ demo - geometric models, particles, HUD, gates, merchant, skills, boss fight.");
}

static void drawHUD()
{
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); gluOrtho2D(0, g_width, 0, g_height);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();

    if (g_state == GameState::Start)
    {
        drawCinematicStartScreen();
        glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_LIGHTING);
        return;
    }

    float hp = g_player.health / g_player.maxHealth, sp = g_player.shield / g_player.maxShield;
    rect(20, g_height-201, 310, 181, .015f,.012f,.032f);
    rect(28, g_height-45, 260, 18, .18f,.02f,.02f); rect(28, g_height-45, 260*hp, 18, .9f,.02f,.02f);
    rect(28, g_height-70, 260, 16, .05f,.05f,.08f); rect(28, g_height-70, 260*sp, 16, .08f,.5f,1);
    glColor3f(.85f,.88f,1.0f);
    glLineWidth(1.5f);
    glBegin(GL_LINE_LOOP); glVertex2f(28,g_height-45); glVertex2f(288,g_height-45); glVertex2f(288,g_height-27); glVertex2f(28,g_height-27); glEnd();
    glBegin(GL_LINE_LOOP); glVertex2f(28,g_height-70); glVertex2f(288,g_height-70); glVertex2f(288,g_height-54); glVertex2f(28,g_height-54); glEnd();
    glLineWidth(1.0f);
    glColor3f(1,1,1);
    drawText(32,g_height-41,"Health");
    drawText(32,g_height-66,"Shield");
    char buf[256];
    std::snprintf(buf,sizeof(buf),"Score:%d  Currency:%d  Skill Points:%d",g_player.score,g_player.currency,g_player.skillPoints);
    drawText(28,g_height-95,buf);
    std::snprintf(buf,sizeof(buf),"Inventory H:%d J:%d G:%d  Weapon:%s",g_player.healthPotions,g_player.shieldPotions,g_player.grenades,
        g_player.weapon==WeaponType::ArcCannon?"Arc Cannon":(g_player.weapon==WeaponType::Plasma?"Plasma Rifle":"Blaster"));
    drawText(28,g_height-118,buf);
    drawText(28,g_height-141,skillStatus());
    std::snprintf(buf,sizeof(buf),"Damage:%.0f  Speed:%.1f  MaxShield:%.0f  Dash:%s",g_player.damage,g_player.speed,g_player.maxShield,
        g_player.dashSkill ? (g_player.dashCooldown <= 0 ? "READY" : "COOLDOWN") : "LOCKED");
    drawText(28,g_height-164,buf);
    std::snprintf(buf,sizeof(buf),"Difficulty: %s", difficultyName());
    glColor3f(.65f,.9f,1.0f); drawText(28,g_height-187,buf);
    glColor3f(.0f,.9f,1.0f);
    glBegin(GL_LINES);
    glVertex2f(g_width*.5f-12,g_height*.5f); glVertex2f(g_width*.5f-4,g_height*.5f);
    glVertex2f(g_width*.5f+4,g_height*.5f); glVertex2f(g_width*.5f+12,g_height*.5f);
    glVertex2f(g_width*.5f,g_height*.5f-12); glVertex2f(g_width*.5f,g_height*.5f-4);
    glVertex2f(g_width*.5f,g_height*.5f+4); glVertex2f(g_width*.5f,g_height*.5f+12);
    glEnd();
    glColor3f(1,1,1);
    std::string objective = "Objective: Collect 3 power cells";
    if (g_gateOpen && !g_secondGateOpen)
    {
        char objBuf[128];
        std::snprintf(objBuf,sizeof(objBuf),"Objective: Destroy the corruption pillars. Left: %d",activeGatePillars());
        objective = objBuf;
    }
    else if (g_gateOpen && g_secondGateOpen && !g_thirdGateOpen)
    {
        objective = "Objective: Align the cosmic beam mirrors";
    }
    else if (g_gateOpen && g_secondGateOpen && g_thirdGateOpen)
    {
        if (g_boss.alive && !g_boss.active) objective = "Objective: Enter the boss arena";
        else objective = g_boss.alive ? "Objective: Defeat the boss" : "Objective: Reach the ship";
    }
    drawText(28,42,objective);
    std::snprintf(buf,sizeof(buf),"Distance to Ship: %.0f m", dist2D(g_player.pos, {0,SHIP_LANDING_Y,0}));
    glColor3f(.65f,.9f,1.0f); drawText(28,64,buf);
    glColor3f(1,1,1);
    drawText(28,20,"Mouse look | Left-click/SPACE shoot | Right-click dash | WASD/arrows camera-relative move | E interact | K skills | H/J potions | G grenade | R restart");
    if (g_subtitleTimer > 0) drawText(28,88,g_subtitle);

    if (g_areaTitleTimer > 0.0f)
    {
        float glow = .55f + .45f * (g_areaTitleTimer / 3.0f);
        rect(g_width/2-185, g_height/2+118, 370, 44, .025f, .01f, .055f);
        glColor3f(.1f * glow, .85f * glow, 1.0f * glow);
        drawText(g_width/2-72, g_height/2+137, g_areaTitle);
    }
    if (g_bossIntroTimer > 0.0f)
    {
        rect(g_width/2-240, g_height/2+65, 480, 55, .07f,.0f,.055f);
        glColor3f(1.0f,.18f,.78f);
        drawText(g_width/2-172, g_height/2+88, "FINAL BOSS: CORRUPTED COSMIC BEAST");
    }

    if (g_shopOpen)
    {
        rect(g_width-390,g_height-230,360,205,.03f,.02f,.06f);
        glColor3f(.9f,.95f,1); drawText(g_width-375,g_height-55,"MERCHANT SHOP");
        drawText(g_width-375,g_height-80,"1 Health Potion 25");
        drawText(g_width-375,g_height-105,"2 Shield Potion 30");
        drawText(g_width-375,g_height-130,"3 Grenade 35");
        drawText(g_width-375,g_height-155,"4 Arc Cannon 130");
        drawText(g_width-375,g_height-180,"5 Damage Upgrade 90");
        drawText(g_width-375,g_height-205,"6 Servo Speed 80");
    }
    if (g_skillOpen)
    {
        rect(g_width-420,g_height-210,390,185,.02f,.04f,.06f);
        glColor3f(.9f,1,.9f); drawText(g_width-405,g_height-55,"SKILL TREE");
        std::snprintf(buf,sizeof(buf),"1 Weapon Damage I - %d pts",skillCost(1)); drawText(g_width-405,g_height-80,buf);
        std::snprintf(buf,sizeof(buf),"2 Plasma Rifle - %d pts",skillCost(2)); drawText(g_width-405,g_height-105,buf);
        std::snprintf(buf,sizeof(buf),"3 Shield Capacity - %d pts",skillCost(3)); drawText(g_width-405,g_height-130,buf);
        std::snprintf(buf,sizeof(buf),"4 Dash Upgrade - %d pts",skillCost(4)); drawText(g_width-405,g_height-155,buf);
        std::snprintf(buf,sizeof(buf),"5 Boss Hunter - %d pts",skillCost(5)); drawText(g_width-405,g_height-180,buf);
    }
    if (g_boss.active && g_boss.alive)
    {
        rect(g_width/2-390, g_height-42, 780, 24, .12f,0,0);
        rect(g_width/2-390, g_height-42, 780*(g_boss.health/g_boss.maxHealth), 24, .9f,.05f,.25f);
        rect(g_width/2-390, g_height-18, 780, 3, .75f,.05f,1.0f);
        glColor3f(1,.9f,.95f); drawText(g_width/2-82,g_height-36,"CORRUPTED TITAN");
        if (g_boss.enraged) { glColor3f(1,.42f,.8f); drawText(g_width/2-55,g_height-58,"RAGE PHASE"); }
    }
    if (g_state == GameState::Start)
    {
        rect(130,130,g_width-260,g_height-260,.02f,.01f,.05f);
        glColor3f(.9f,.8f,1); drawText(170,g_height-180,"ROBOT PLANET: ESCAPE FROM THE CORRUPTED VALLEY");
        drawText(170,g_height-225,"A stranded robot must cross an alien valley, buy supplies, unlock skills, defeat the boss, and reach the ship.");
        drawText(170,g_height-265,"Press ENTER to start. Press R anytime to restart.");
        drawText(170,g_height-300,"Controls: mouse look, left-click/SPACE shoot, right-click dash, WASD/arrows move, E interact, K skills, H/J potions, G grenade.");
    }
    if (g_state == GameState::Win || g_state == GameState::Lose)
    {
        rect(240,210,g_width-480,230,.02f,.01f,.04f);
        glColor3f(1,1,1);
        drawText(280,390,g_state==GameState::Win?"YOU ESCAPED THE CORRUPTED VALLEY":"GAME OVER");
        std::snprintf(buf,sizeof(buf),"Final Score: %d   Rank: %s",g_player.score,rankText(g_player.score).c_str());
        drawText(280,345,buf);
        drawText(280,305,"Press R to restart from the crash site.");
    }
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

static void display()
{
    float now =
#if defined(ROBOTPLANET_USE_GLUT)
        glutGet(GLUT_ELAPSED_TIME) * 0.001f;
#else
        GetTickCount() * 0.001f;
#endif
    float dt = std::clamp(now - g_lastTime, 0.0f, 0.05f);
    g_lastTime = now;
    updateGame(dt);

    glClearColor(0.12f, 0.04f, 0.20f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluPerspective(62.0, double(g_width)/double(g_height), .1, 450.0);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();

    float yaw = g_cameraYaw * PI / 180.0f;
    float pitch = g_cameraPitch * PI / 180.0f;
    Vec3 f(std::cos(yaw), std::sin(yaw), 0);
    float cameraDistance = 10.5f;
    Vec3 desiredEye = g_player.pos - f * (cameraDistance * std::cos(pitch)) + Vec3(0,0,4.0f + cameraDistance * std::sin(pitch));
    Vec3 desiredTarget = g_player.pos + f * 5.6f + Vec3(0,0,1.45f);
    if (!g_cameraInitialized)
    {
        g_cameraEye = desiredEye;
        g_cameraTarget = desiredTarget;
        g_cameraInitialized = true;
    }
    float follow = 1.0f - std::pow(0.001f, dt);
    g_cameraEye += (desiredEye - g_cameraEye) * follow;
    g_cameraTarget += (desiredTarget - g_cameraTarget) * follow;
    float shake = g_cameraShake * g_cameraShake;
    Vec3 shakeOffset(std::sin(now * 55.0f) * shake, std::cos(now * 43.0f) * shake, std::sin(now * 39.0f) * shake * .45f);
    Vec3 eye = g_cameraEye + shakeOffset;
    Vec3 target = g_cameraTarget;
    gluLookAt(eye.x,eye.y,eye.z,target.x,target.y,target.z,0,0,1);

    GLfloat fogColor[] = {
        g_player.pos.y > 116.0f ? .20f : .12f,
        g_player.pos.y > 116.0f ? .025f : .04f,
        g_player.pos.y > 116.0f ? .09f : .22f,
        1.0f
    };
    glFogfv(GL_FOG_COLOR, fogColor);
    glFogf(GL_FOG_DENSITY, g_player.pos.y > 116.0f ? .015f : .010f);

    GLfloat lightPos[] = {-25.f, -20.f, 70.f, 1.f};
    GLfloat lightCol[] = {.75f,.55f,1.f,1.f};
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, lightCol);
    GLfloat shipLight[] = {0.f, SHIP_LANDING_Y, 28.f, 1.f};
    GLfloat shipCol[] = {.0f,.78f,1.f,1.f};
    glLightfv(GL_LIGHT1, GL_POSITION, shipLight);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, shipCol);
    GLfloat crystalLight[] = {0.f, 48.f, 10.f, 1.f};
    GLfloat crystalCol[] = {.08f,.75f,1.f,1.f};
    glLightfv(GL_LIGHT2, GL_POSITION, crystalLight);
    glLightfv(GL_LIGHT2, GL_DIFFUSE, crystalCol);
    GLfloat bossLight[] = {g_boss.pos.x, g_boss.pos.y, 12.f, 1.f};
    GLfloat bossCol[] = {g_boss.active ? 1.f : .25f, .02f, g_boss.enraged ? .55f : .32f, 1.f};
    glLightfv(GL_LIGHT3, GL_POSITION, bossLight);
    glLightfv(GL_LIGHT3, GL_DIFFUSE, bossCol);

    drawWorld();
    drawLandmarks();
    drawThirdGatePuzzle();
    drawNavigationAids();
    drawCrystalsCellsGateShip();
    for (const Enemy& e : g_enemies) if (e.alive)
    {
        if (e.type == EnemyType::Dog) drawDog(e);
        else if (e.type == EnemyType::Alien) drawAlien(e);
        else drawGiant(e);
    }
    drawBoss();
    drawRobot(g_player);
    drawProjectilesParticles();
    drawFloatingTexts3D();
    drawHUD();

#if defined(ROBOTPLANET_USE_GLUT)
    glutSwapBuffers();
    glutPostRedisplay();
#else
    SwapBuffers(g_hdc);
#endif
}

static void reshape(int w, int h)
{
    g_width = std::max(1, w); g_height = std::max(1, h);
    glViewport(0,0,g_width,g_height);
}

static void specialDown(int key)
{
#if defined(ROBOTPLANET_USE_GLUT)
    if (key == GLUT_KEY_UP) g_special[0] = true;
    if (key == GLUT_KEY_DOWN) g_special[1] = true;
    if (key == GLUT_KEY_LEFT) g_special[2] = true;
    if (key == GLUT_KEY_RIGHT) g_special[3] = true;
#else
    if (key == VK_UP) g_special[0] = true;
    if (key == VK_DOWN) g_special[1] = true;
    if (key == VK_LEFT) g_special[2] = true;
    if (key == VK_RIGHT) g_special[3] = true;
#endif
}

static void specialUp(int key)
{
#if defined(ROBOTPLANET_USE_GLUT)
    if (key == GLUT_KEY_UP) g_special[0] = false;
    if (key == GLUT_KEY_DOWN) g_special[1] = false;
    if (key == GLUT_KEY_LEFT) g_special[2] = false;
    if (key == GLUT_KEY_RIGHT) g_special[3] = false;
#else
    if (key == VK_UP) g_special[0] = false;
    if (key == VK_DOWN) g_special[1] = false;
    if (key == VK_LEFT) g_special[2] = false;
    if (key == VK_RIGHT) g_special[3] = false;
#endif
}

static void mouseMove(int x, int y)
{
#if defined(ROBOTPLANET_USE_GLUT)
    static bool warping = false;
    if (warping)
    {
        warping = false;
        g_lastMouseX = x;
        g_lastMouseY = y;
        return;
    }
#endif
    if (!g_hasMouse)
    {
        g_lastMouseX = x;
        g_lastMouseY = y;
        g_hasMouse = true;
        return;
    }

    int dx = x - g_lastMouseX;
    int dy = y - g_lastMouseY;
    g_lastMouseX = x;
    g_lastMouseY = y;

    g_cameraYaw -= dx * 0.18f;
    g_cameraPitch = std::clamp(g_cameraPitch + dy * 0.12f, 10.0f, 48.0f);

    if (g_state == GameState::Playing)
    {
#if defined(ROBOTPLANET_USE_GLUT)
        int cx = g_width / 2;
        int cy = g_height / 2;
        if (std::abs(x - cx) > g_width / 4 || std::abs(y - cy) > g_height / 4)
        {
            warping = true;
            glutWarpPointer(cx, cy);
            g_lastMouseX = cx;
            g_lastMouseY = cy;
        }
#elif defined(_WIN32)
        if (g_hwnd && GetForegroundWindow() == g_hwnd)
        {
            POINT center{g_width / 2, g_height / 2};
            ClientToScreen(g_hwnd, &center);
            SetCursorPos(center.x, center.y);
            g_lastMouseX = g_width / 2;
            g_lastMouseY = g_height / 2;
        }
#endif
    }
}

static void mouseButton(int button, bool down)
{
#if defined(ROBOTPLANET_USE_GLUT)
    if (button == GLUT_LEFT_BUTTON)
#else
    if (button == 0)
#endif
    {
        g_mouseShoot = down;
        if (down && g_state == GameState::Playing)
        {
            shoot();
        }
    }
#if defined(ROBOTPLANET_USE_GLUT)
    if (button == GLUT_RIGHT_BUTTON)
#else
    if (button == 1)
#endif
    {
        g_rightMouseDashDown = down;
        if (down && g_state == GameState::Playing)
        {
            tryDash(Vec3());
        }
    }
}

static void initGL()
{
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_LIGHT2);
    glEnable(GL_LIGHT3);
    glEnable(GL_COLOR_MATERIAL);
    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);
    glPointSize(2.2f);
    GLfloat globalAmbient[] = {.075f,.04f,.12f,1};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, globalAmbient);
    GLfloat fogColor[] = {.12f,.04f,.2f,1};
    glEnable(GL_FOG);
    glFogfv(GL_FOG_COLOR, fogColor);
    glFogf(GL_FOG_DENSITY, .012f);
    glFogi(GL_FOG_MODE, GL_EXP2);
    g_quadric = gluNewQuadric();
    initStars();
    resetGame();
#ifdef _WIN32
    startBackgroundMusic();
#endif
}

#if defined(ROBOTPLANET_USE_GLUT)
static void glutKeyDown(unsigned char key, int, int) { keyDown(key); }
static void glutKeyUp(unsigned char key, int, int) { keyUp(key); }
static void glutSpecialDown(int key, int, int) { specialDown(key); }
static void glutSpecialUp(int key, int, int) { specialUp(key); }
static void glutMouseMove(int x, int y) { mouseMove(x, y); }
static void glutMouseButton(int button, int state, int, int) { mouseButton(button, state == GLUT_DOWN); }

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(g_width, g_height);
    glutCreateWindow("Robot Planet: Escape From The Corrupted Valley");
    initGL();
    g_lastTime = glutGet(GLUT_ELAPSED_TIME) * .001f;
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(glutKeyDown);
    glutKeyboardUpFunc(glutKeyUp);
    glutSpecialFunc(glutSpecialDown);
    glutSpecialUpFunc(glutSpecialUp);
    glutPassiveMotionFunc(glutMouseMove);
    glutMotionFunc(glutMouseMove);
    glutMouseFunc(glutMouseButton);
    glutMainLoop();
    return 0;
}
#else
static void initFont()
{
    HFONT font = CreateFontA(16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,ANSI_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,FF_DONTCARE,"Consolas");
    SelectObject(g_hdc, font);
    g_fontBase = glGenLists(256);
    wglUseFontBitmapsA(g_hdc, 0, 255, g_fontBase);
}

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_SIZE: reshape(LOWORD(lParam), HIWORD(lParam)); return 0;
    case WM_CLOSE: g_running = false; PostQuitMessage(0); return 0;
    case WM_MOUSEMOVE: mouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)); return 0;
    case WM_LBUTTONDOWN:
        SetFocus(hWnd);
        SetCapture(hWnd);
        g_mouseShoot = true;
        if (g_state == GameState::Playing)
        {
            shoot();
        }
        return 0;
    case WM_LBUTTONUP:
        g_mouseShoot = false;
        ReleaseCapture();
        return 0;
    case WM_RBUTTONDOWN:
        SetFocus(hWnd);
        SetCapture(hWnd);
        g_rightMouseDashDown = true;
        if (g_state == GameState::Playing)
        {
            tryDash(Vec3());
        }
        return 0;
    case WM_RBUTTONUP:
        g_rightMouseDashDown = false;
        ReleaseCapture();
        return 0;
    case WM_CONTEXTMENU:
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_SHIFT || wParam == VK_LSHIFT || wParam == VK_RSHIFT)
        {
            g_shiftDown = true;
            if (g_state == GameState::Playing)
            {
                tryDash(Vec3());
            }
            return 0;
        }
        if (wParam == VK_UP || wParam == VK_DOWN || wParam == VK_LEFT || wParam == VK_RIGHT) specialDown((int)wParam);
        else if (wParam == VK_RETURN) keyDown(13);
        else if (wParam == VK_SPACE) keyDown(' ');
        else if (wParam == VK_ESCAPE) keyDown(27);
        else if (wParam >= '0' && wParam <= '9') keyDown((unsigned char)wParam);
        else if (wParam >= 'A' && wParam <= 'Z') keyDown((unsigned char)wParam);
        return 0;
    case WM_KEYUP:
        if (wParam == VK_SHIFT || wParam == VK_LSHIFT || wParam == VK_RSHIFT)
        {
            g_shiftDown = false;
            return 0;
        }
        if (wParam == VK_UP || wParam == VK_DOWN || wParam == VK_LEFT || wParam == VK_RIGHT) specialUp((int)wParam);
        else if (wParam == VK_SPACE) keyUp(' ');
        else if (wParam >= 'A' && wParam <= 'Z') keyUp((unsigned char)wParam);
        return 0;
    }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

int main()
{
    HINSTANCE hInst = GetModuleHandleA(nullptr);
    WNDCLASSA wc = {};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = "RobotPlanetOpenGLWindow";
    RegisterClassA(&wc);
    g_hwnd = CreateWindowA(wc.lpszClassName, "Robot Planet: Escape From The Corrupted Valley",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, g_width, g_height, nullptr, nullptr, hInst, nullptr);
    g_hdc = GetDC(g_hwnd);
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof(pfd); pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32; pfd.cDepthBits = 24;
    int pf = ChoosePixelFormat(g_hdc, &pfd);
    SetPixelFormat(g_hdc, pf, &pfd);
    g_hrc = wglCreateContext(g_hdc);
    wglMakeCurrent(g_hdc, g_hrc);
    initFont();
    initGL();
    g_lastTime = GetTickCount() * .001f;
    MSG msg;
    while (g_running)
    {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        display();
        Sleep(1);
    }
    PlaySoundA(nullptr, nullptr, 0);
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(g_hrc);
    ReleaseDC(g_hwnd, g_hdc);
    return 0;
}
#endif
