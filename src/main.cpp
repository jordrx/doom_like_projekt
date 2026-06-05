#include <SFML/Graphics.hpp>
#include <CMath>
#include <string>
#include <cstdint>
#include <algorithm>

// ── MAP ────────────────────────────────────────────────────────────────────
// MODIF : plus grande, couloir central + pièces sur les côtés
const int MAP_W = 20;
const int MAP_H = 16;

const float MOVE_SPEED   = 3.0f;
const float ROTATE_SPEED = 3.0f;
const float FOV          = 3.14159f / 3.0f;
const int   SCREEN_W     = 800;
const int   SCREEN_H     = 600;
const float MAX_DEATH    = 20.0f;

const int   IDLE_FRAMES     = 2;
const int   SHOOT_FRAMES    = 3;
const int   RELOAD_FRAMES   = 4;
const float IDLE_FRAME_DUR  = 0.20f;
const float SHOOT_FRAME_DUR = 0.06f;
const float RELOAD_FRAME_DUR= 0.09f;
const int   GUN_DISPLAY_W   = 200;
const int   GUN_DISPLAY_H   = 150;

const float PROJ_SPEED = 12.0f;
const float PROJ_SCALE = 0.25f;

// MODIF : spawn géré par le système de vagues — MAX_ENEMIES conservé
const float SPAWN_INTERVAL = 2.5f;
const int   MAX_ENEMIES    = 20;

float playerHP = 100.0f;

// MODIF : nouvelle map — couloir central (lignes 6-7) + pièces de chaque côté
// Les 0 aux bords des murs intérieurs (lignes 5,8,12) sont les « portes »
int map[MAP_H][MAP_W] = {
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
    {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},  // mur avec porte (col 2)
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},  // couloir central
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},  // mur avec porte (col 2)
    {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},  // mur avec porte (col 2)
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
};

struct Enemy {
    float x, y;
    bool  alive;
    bool  dying      = false;
    float dyingTimer = 0.0f;
    float speed      = 1.5f;
};

struct Projectile {
    float x, y;
    float dx, dy;
    bool  alive;
};

std::vector<Enemy>      enemies;
std::vector<Projectile> projectiles;

// ── AJOUT : variables du système de vagues ─────────────────────────────────
int   currentWave    = 1;
int   catsPerWave    = 5;
int   catsSpawned    = 0;
bool  waveActive     = false;
float waveStartTimer = 3.0f;   // délai avant la 1ère vague

// AJOUT : poisson (munitions)
int  fishAmmo           = 10;
const int   MAX_AMMO       = 20;
const float FRIDGE_X       = 2.0f;   // position du frigo dans la map
const float FRIDGE_Y       = 2.0f;
const float INTERACT_DIST  = 1.5f;


void drawWeaponSprite(
    std::vector<uint8_t>& pixels,
    const sf::Image& sheet,
    int frame, int nFrames,
    float yOffset)
{
    sf::Vector2u sz = sheet.getSize();
    int frameW = sz.x / nFrames;
    int frameH = sz.y;

    int baseX = SCREEN_W / 2 - GUN_DISPLAY_W / 2;
    int baseY = (int)(SCREEN_H - GUN_DISPLAY_H + yOffset);

    for (int y = 0; y < GUN_DISPLAY_H; y++)
    {
        for (int x = 0; x < GUN_DISPLAY_W; x++)
        {
            int sx = baseX + x;
            int sy = baseY + y;
            if (sx < 0 || sx >= SCREEN_W || sy < 0 || sy >= SCREEN_H) continue;

            int texX = frame * frameW + x * frameW / GUN_DISPLAY_W;
            int texY = y * frameH / GUN_DISPLAY_H;
            texX = std::max(0, std::min((int)sz.x - 1, texX));
            texY = std::max(0, std::min((int)sz.y - 1, texY));

            sf::Color c = sheet.getPixel(sf::Vector2u(texX, texY));
            if (c.a < 128) continue;

            int index = (sy * SCREEN_W + sx) * 4;
            pixels[index]   = c.r;
            pixels[index+1] = c.g;
            pixels[index+2] = c.b;
            pixels[index+3] = 255;
        }
    }
}

// MODIF : resetGame réinitialise aussi les variables de vague et de poisson
void resetGame(float& playerX, float& playerY, float& angle, float& playerHP, float& spawnTimer)
{
    playerX   = 6.0f;   // spawn dans le couloir central
    playerY   = 6.5f;
    angle     = 0.0f;
    playerHP  = 100.0f;
    enemies.clear();
    projectiles.clear();
    spawnTimer     = 0.0f;
    // AJOUT reset vagues
    currentWave    = 1;
    catsPerWave    = 5;
    catsSpawned    = 0;
    waveActive     = false;
    waveStartTimer = 3.0f;
    fishAmmo       = 10;
}

// MODIF : spawnEnemy utilise les bords de la nouvelle map
void spawnEnemy(float playerX, float playerY)
{
    const float spawnPoints[][2] = {
        { 1.5f,  1.5f},
        {18.5f,  1.5f},
        {18.5f, 14.5f},
        { 1.5f, 14.5f},
        {10.0f,  1.5f},
        {10.0f, 14.5f},
    };

    float bestDist = -1.0f;
    int   bestIdx  = 0;
    for (int i = 0; i < 6; i++)
    {
        float dx = spawnPoints[i][0] - playerX;
        float dy = spawnPoints[i][1] - playerY;
        float d  = dx * dx + dy * dy;
        if (d > bestDist) { bestDist = d; bestIdx = i; }
    }

    Enemy e;
    e.x          = spawnPoints[bestIdx][0];
    e.y          = spawnPoints[bestIdx][1];
    e.alive      = true;
    e.dying      = false;
    e.dyingTimer = 0.0f;
    e.speed      = 1.5f + currentWave * 0.1f; // légère accélération par vague
    enemies.push_back(e);
}

int main()
{
    sf::RenderWindow window(sf::VideoMode({800, 600}), "Cat Doom");

    float spawnTimer = 0.0f;
    float playerX    = 6.0f;
    float playerY    = 6.5f;
    float angle      = 0.0f;

    sf::Clock clock;

    sf::Texture texture;
    if (!texture.resize(sf::Vector2u(SCREEN_W, SCREEN_H))) return -1;
    std::vector<uint8_t> pixels(SCREEN_W * SCREEN_H * 4, 255);
    std::vector<float>   zBuffer(SCREEN_W, 0.0f);
    sf::Sprite sprite(texture);

    sf::Font font;
    if (!font.openFromFile("font.ttf")) return -1;

    sf::Image wallTexture;
    if (!wallTexture.loadFromFile("wall.png")) return -1;
    sf::Vector2u texSize = wallTexture.getSize();

    sf::Image enemyTexture;
    if (!enemyTexture.loadFromFile("enemy.png")) return -1;
    sf::Vector2u enemyTexSize   = enemyTexture.getSize();
    const uint8_t* enemyPixels  = (const uint8_t*)enemyTexture.getPixelsPtr();

    sf::Image enemyHitTexture;
    if (!enemyHitTexture.loadFromFile("enemy_hit.png")) return -1;
    sf::Vector2u enemyHitTexSize    = enemyHitTexture.getSize();
    const uint8_t* enemyHitPixels   = (const uint8_t*)enemyHitTexture.getPixelsPtr();

    sf::Image projTexture;
    if (!projTexture.loadFromFile("projectile.png")) return -1;
    sf::Vector2u projTexSize = projTexture.getSize();

    sf::Image sheetIdle, sheetShoot, sheetReload;
    if (!sheetIdle  .loadFromFile("weapon_idle.png"))   return -1;
    if (!sheetShoot .loadFromFile("weapon_shoot.png"))  return -1;
    if (!sheetReload.loadFromFile("weapon_reload.png")) return -1;

    enum GunState { IDLE, SHOOT, RELOAD };
    GunState gunState = IDLE;
    float gunY        = 0.0f;
    float gunTimer    = 0.0f;
    int   gunFrame    = 0;

    window.setMouseCursorVisible(false);

    enum GameState { MENU, PLAYING, GAME_OVER };   // MODIF : WIN retiré (vagues infinies)
    GameState gameState = MENU;

    while (window.isOpen())
    {
        float dt = clock.restart().asSeconds();

        window.setTitle("x: " + std::to_string(playerX) + " y: " + std::to_string(playerY) + " angle: " + std::to_string(angle));

        while (auto event = window.pollEvent())
            if (event->is<sf::Event::Closed>()) window.close();

        switch (gameState)
        {
        // ── MENU ──────────────────────────────────────────────────────────
        case MENU:
        {
            window.clear(sf::Color::Black);

            sf::Text title(font, "CAT DOOM", 60);
            title.setFillColor(sf::Color::White);
            title.setPosition(sf::Vector2f(220, 180));
            window.draw(title);

            sf::Text sub(font, "Appuie sur ESPACE pour jouer", 24);
            sub.setFillColor(sf::Color(180, 180, 180));
            sub.setPosition(sf::Vector2f(220, 320));
            window.draw(sub);

            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Space))
            {
                resetGame(playerX, playerY, angle, playerHP, spawnTimer);
                gameState = PLAYING;
            }
            break;
        }

        // ── PLAYING ───────────────────────────────────────────────────────
        case PLAYING:
        {
            // ── AJOUT : frigo ─────────────────────────────────────────────
            float fridgeDx   = playerX - FRIDGE_X;
            float fridgeDy   = playerY - FRIDGE_Y;
            bool  nearFridge = (fridgeDx*fridgeDx + fridgeDy*fridgeDy) < INTERACT_DIST*INTERACT_DIST;

            if (nearFridge && sf::Keyboard::isKeyPressed(sf::Keyboard::Key::E))
                fishAmmo = MAX_AMMO;

            // Shoot — MODIF : nécessite fishAmmo > 0
            if (sf::Mouse::isButtonPressed(sf::Mouse::Button::Left)
                && gunState == IDLE && fishAmmo > 0)
            {
                fishAmmo--;
                gunState = SHOOT;
                gunFrame = 0;
                gunTimer = 0.0f;

                Projectile p;
                p.x     = playerX;
                p.y     = playerY;
                p.dx    = std::cos(angle);
                p.dy    = std::sin(angle);
                p.alive = true;
                projectiles.push_back(p);
            }

            // Animation arme — inchangée
            gunTimer += dt;
            if (gunState == SHOOT)
            {
                gunY += 300.0f * dt;
                if (gunTimer >= SHOOT_FRAME_DUR)
                {
                    gunTimer -= SHOOT_FRAME_DUR;
                    gunFrame++;
                    if (gunFrame >= SHOOT_FRAMES)
                    { gunState = RELOAD; gunFrame = 0; gunTimer = 0.0f; }
                }
            }
            else if (gunState == RELOAD)
            {
                gunY -= 200.0f * dt;
                if (gunY < 0.0f) gunY = 0.0f;
                if (gunTimer >= RELOAD_FRAME_DUR)
                {
                    gunTimer -= RELOAD_FRAME_DUR;
                    gunFrame++;
                    if (gunFrame >= RELOAD_FRAMES)
                    { gunY = 0.0f; gunState = IDLE; gunFrame = 0; gunTimer = 0.0f; }
                }
            }
            else
            {
                gunY = std::sin(gunTimer * 3.0f) * 5.0f;
                if (gunTimer >= IDLE_FRAME_DUR)
                { gunTimer -= IDLE_FRAME_DUR; gunFrame = (gunFrame + 1) % IDLE_FRAMES; }
            }

            // Rotation / mouvement — inchangés
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))  angle -= ROTATE_SPEED * dt;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) angle += ROTATE_SPEED * dt;

            sf::Vector2i mousePos = sf::Mouse::getPosition(window);
            sf::Mouse::setPosition(sf::Vector2i(SCREEN_W / 2, SCREEN_H / 2), window);
            angle += (mousePos.x - SCREEN_W / 2) * 0.002f;

            float dx      = std::cos(angle) * MOVE_SPEED * dt;
            float dy      = std::sin(angle) * MOVE_SPEED * dt;
            float strafeX = std::cos(angle + 3.14159f / 2) * MOVE_SPEED * dt;
            float strafeY = std::sin(angle + 3.14159f / 2) * MOVE_SPEED * dt;

            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Z))
            {
                if (map[int(playerY)][int(playerX + dx)] == 0) playerX += dx;
                if (map[int(playerY + dy)][int(playerX)] == 0) playerY += dy;
            }
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S))
            {
                if (map[int(playerY)][int(playerX - dx)] == 0) playerX -= dx;
                if (map[int(playerY - dy)][int(playerX)] == 0) playerY -= dy;
            }
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Q))
            {
                if (map[int(playerY)][int(playerX - strafeX)] == 0) playerX -= strafeX;
                if (map[int(playerY - strafeY)][int(playerX)] == 0) playerY -= strafeY;
            }
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D))
            {
                if (map[int(playerY)][int(playerX + strafeX)] == 0) playerX += strafeX;
                if (map[int(playerY + strafeY)][int(playerX)] == 0) playerY += strafeY;
            }

            // Projectiles — inchangé
            for (auto& p : projectiles)
            {
                if (!p.alive) continue;
                p.x += p.dx * PROJ_SPEED * dt;
                p.y += p.dy * PROJ_SPEED * dt;
                if (map[(int)p.y][(int)p.x] == 1) { p.alive = false; continue; }
                for (auto& e : enemies)
                {
                    if (!e.alive || e.dying) continue;
                    float ex = e.x - p.x, ey = e.y - p.y;
                    if (ex*ex + ey*ey < 0.3f*0.3f)
                    { e.dying = true; e.dyingTimer = 0.0f; p.alive = false; break; }
                }
            }
            projectiles.erase(
                std::remove_if(projectiles.begin(), projectiles.end(),
                    [](const Projectile& p){ return !p.alive; }),
                projectiles.end());

            // ── AJOUT : système de vagues ──────────────────────────────────
            int aliveCount = 0;
            for (auto& e : enemies) if (e.alive) aliveCount++;

            if (!waveActive)
            {
                waveStartTimer -= dt;
                if (waveStartTimer <= 0.0f)
                {
                    waveActive    = true;
                    catsSpawned   = 0;
                    catsPerWave   = 5 + (currentWave - 1) * 3;
                }
            }
            else
            {
                spawnTimer += dt;
                if (spawnTimer >= SPAWN_INTERVAL
                    && catsSpawned < catsPerWave
                    && aliveCount < MAX_ENEMIES)
                {
                    spawnEnemy(playerX, playerY);
                    catsSpawned++;
                    spawnTimer = 0.0f;
                }
                // Vague terminée ?
                if (catsSpawned >= catsPerWave && aliveCount == 0)
                {
                    currentWave++;
                    waveActive     = false;
                    waveStartTimer = 5.0f;
                }
            }

            // Enemy movement — inchangé
            for (auto& e : enemies)
            {
                if (!e.alive) continue;
                if (e.dying)
                {
                    e.dyingTimer += dt;
                    if (e.dyingTimer >= 1.0f) e.alive = false;
                    continue;
                }
                float edx  = playerX - e.x;
                float edy  = playerY - e.y;
                float dist = std::sqrt(edx*edx + edy*edy);
                if (dist > 0.5f)
                {
                    edx /= dist; edy /= dist;
                    float newX = e.x + edx * e.speed * dt;
                    float newY = e.y + edy * e.speed * dt;
                    if (map[int(e.y)][int(newX)] == 0) e.x = newX;
                    if (map[int(newY)][int(e.x)] == 0) e.y = newY;
                }
                if (dist < 0.5f) playerHP -= 20.0f * dt;
                playerHP = std::max(0.0f, playerHP);
            }

            // Raycasting — inchangé
            for (int col = 0; col < SCREEN_W; col++)
            {
                float rayAngle = angle - FOV / 2.0f + FOV * col / float(SCREEN_W);
                float rayDirX  = std::cos(rayAngle);
                float rayDirY  = std::sin(rayAngle);

                int mapX = (int)playerX;
                int mapY = (int)playerY;

                float deltaDistX = std::abs(1.0f / rayDirX);
                float deltaDistY = std::abs(1.0f / rayDirY);

                int   stepX, stepY;
                float sideDistX, sideDistY;

                if (rayDirX < 0) { stepX = -1; sideDistX = (playerX - mapX) * deltaDistX; }
                else             { stepX =  1; sideDistX = (mapX + 1.0f - playerX) * deltaDistX; }
                if (rayDirY < 0) { stepY = -1; sideDistY = (playerY - mapY) * deltaDistY; }
                else             { stepY =  1; sideDistY = (mapY + 1.0f - playerY) * deltaDistY; }

                bool hit = false; int side;
                while (!hit)
                {
                    if (sideDistX < sideDistY) { sideDistX += deltaDistX; mapX += stepX; side = 0; }
                    else                       { sideDistY += deltaDistY; mapY += stepY; side = 1; }
                    if (map[mapY][mapX] == 1) hit = true;
                }

                float dist;
                if (side == 0) dist = (mapX - playerX + (1 - stepX) / 2.0f) / rayDirX;
                else           dist = (mapY - playerY + (1 - stepY) / 2.0f) / rayDirY;

                float wallX;
                if (side == 0) wallX = playerY + dist * rayDirY;
                else           wallX = playerX + dist * rayDirX;
                wallX -= std::floor(wallX);

                int texX = (int)(wallX * texSize.x);
                if (side == 0 && rayDirX > 0) texX = texSize.x - texX - 1;
                if (side == 1 && rayDirY < 0) texX = texSize.x - texX - 1;

                int wallH    = (int)(SCREEN_H / dist);
                int top_real = (SCREEN_H - wallH) / 2;
                int top      = std::max(0, top_real);
                int bot      = std::min(SCREEN_H, (SCREEN_H + wallH) / 2);

                zBuffer[col] = dist;

                for (int y = 0; y < SCREEN_H; y++)
                {
                    int index = (y * SCREEN_W + col) * 4;
                    if (y < top)
                    { pixels[index]=50; pixels[index+1]=50; pixels[index+2]=50; }
                    else if (y < bot)
                    {
                        int texY = ((y - top_real) * (int)texSize.y) / wallH;
                        texY = std::max(0, std::min((int)texSize.y - 1, texY));
                        sf::Color color = wallTexture.getPixel(sf::Vector2u(texX, texY));
                        if (side == 1) { color.r /= 2; color.g /= 2; color.b /= 2; }
                        pixels[index]=color.r; pixels[index+1]=color.g; pixels[index+2]=color.b;
                    }
                    else
                    { pixels[index]=100; pixels[index+1]=100; pixels[index+2]=100; }
                    pixels[index+3] = 255;
                }
            }

            // Enemy drawing — inchangé
            std::sort(enemies.begin(), enemies.end(), [&](const Enemy& a, const Enemy& b)
            {
                float da = (a.x-playerX)*(a.x-playerX)+(a.y-playerY)*(a.y-playerY);
                float db = (b.x-playerX)*(b.x-playerX)+(b.y-playerY)*(b.y-playerY);
                return da > db;
            });

            for (auto& e : enemies)
            {
                if (!e.alive) continue;
                const uint8_t* texPixels = e.dying ? enemyHitPixels : enemyPixels;
                sf::Vector2u   texSz     = e.dying ? enemyHitTexSize : enemyTexSize;

                float dirX   = std::cos(angle), dirY  = std::sin(angle);
                float planeX = -std::sin(angle) * std::tan(FOV/2.0f);
                float planeY =  std::cos(angle) * std::tan(FOV/2.0f);
                float ex = e.x - playerX, ey = e.y - playerY;
                float invDet    = 1.0f / (planeX*dirY - dirX*planeY);
                float transformX = invDet * (dirY*ex - dirX*ey);
                float transformY = invDet * (-planeY*ex + planeX*ey);
                if (transformY <= 0) continue;

                int spriteScreenX = (int)((SCREEN_W/2) * (1 + transformX/transformY));
                int spriteH = std::abs((int)(SCREEN_H / transformY));
                int spriteW = spriteH;
                int topY  = std::max(0, (SCREEN_H-spriteH)/2);
                int botY  = std::min(SCREEN_H, (SCREEN_H+spriteH)/2);
                int leftX = std::max(0, spriteScreenX-spriteW/2);
                int rightX= std::min(SCREEN_W, spriteScreenX+spriteW/2);

                for (int x = leftX; x < rightX; x++)
                {
                    if (transformY >= zBuffer[x]) continue;
                    int texXe = (int)((x-(spriteScreenX-spriteW/2)) * enemyTexSize.x / spriteW);
                    int texXClamped = std::max(0, std::min((int)enemyTexSize.x-1, texXe));
                    for (int y = topY; y < botY; y++)
                    {
                        int texYe = (int)((y-(SCREEN_H-spriteH)/2) * enemyTexSize.y / spriteH);
                        texYe = std::max(0, std::min((int)enemyTexSize.y-1, texYe));
                        int pixelIndex = (texYe * texSz.x + texXClamped) * 4;
                        if (texPixels[pixelIndex+3] < 128) continue;
                        int index = (y*SCREEN_W+x)*4;
                        pixels[index]=texPixels[pixelIndex]; pixels[index+1]=texPixels[pixelIndex+1];
                        pixels[index+2]=texPixels[pixelIndex+2]; pixels[index+3]=255;
                    }
                }
            }

            // Projectile drawing — inchangé
            for (auto& p : projectiles)
            {
                if (!p.alive) continue;
                float dirX   = std::cos(angle), dirY  = std::sin(angle);
                float planeX = -std::sin(angle)*std::tan(FOV/2.0f);
                float planeY =  std::cos(angle)*std::tan(FOV/2.0f);
                float ex = p.x-playerX, ey = p.y-playerY;
                float invDet    = 1.0f/(planeX*dirY-dirX*planeY);
                float transformX = invDet*(dirY*ex-dirX*ey);
                float transformY = invDet*(-planeY*ex+planeX*ey);
                if (transformY <= 0) continue;

                int spriteScreenX = (int)((SCREEN_W/2)*(1+transformX/transformY));
                int spriteH = std::abs((int)(SCREEN_H/transformY*PROJ_SCALE));
                int spriteW = spriteH;
                int topY=( SCREEN_H-spriteH)/2, botY=(SCREEN_H+spriteH)/2;
                int leftX=spriteScreenX-spriteW/2, rightX=spriteScreenX+spriteW/2;

                for (int x = leftX; x < rightX; x++)
                {
                    if (x<0||x>=SCREEN_W) continue;
                    if (transformY >= zBuffer[x]) continue;
                    int texX = (int)((x-leftX)*projTexSize.x/spriteW);
                    int texXClamped = std::max(0,std::min((int)projTexSize.x-1,texX));
                    for (int y = topY; y < botY; y++)
                    {
                        if (y<0||y>=SCREEN_H) continue;
                        int texY = (int)((y-topY)*projTexSize.y/spriteH);
                        texY = std::max(0,std::min((int)projTexSize.y-1,texY));
                        sf::Color color = projTexture.getPixel(sf::Vector2u(texXClamped,texY));
                        if (color.a < 128) continue;
                        int index=(y*SCREEN_W+x)*4;
                        pixels[index]=color.r; pixels[index+1]=color.g;
                        pixels[index+2]=color.b; pixels[index+3]=255;
                    }
                }
            }

            // Crosshair — inchangé
            int cx=SCREEN_W/2, cy=SCREEN_H/2, size=10;
            for (int x=cx-size;x<=cx+size;x++) { if(x<0||x>=SCREEN_W)continue; int i=(cy*SCREEN_W+x)*4; pixels[i]=pixels[i+1]=pixels[i+2]=pixels[i+3]=255; }
            for (int y=cy-size;y<=cy+size;y++) { if(y<0||y>=SCREEN_H)continue; int i=(y*SCREEN_W+cx)*4; pixels[i]=pixels[i+1]=pixels[i+2]=pixels[i+3]=255; }

            // Gun drawing — inchangé
            {
                const sf::Image* sheet = &sheetIdle; int nFrames = IDLE_FRAMES;
                if      (gunState==SHOOT)  { sheet=&sheetShoot;  nFrames=SHOOT_FRAMES;  }
                else if (gunState==RELOAD) { sheet=&sheetReload; nFrames=RELOAD_FRAMES; }
                drawWeaponSprite(pixels, *sheet, std::min(gunFrame,nFrames-1), nFrames, gunY);
            }

            // Health bar — inchangé
            int barW=200,barH=15,barX=10,barY=SCREEN_H-25;
            for (int y=barY;y<barY+barH;y++)
                for (int x=barX;x<barX+barW;x++)
                { int i=(y*SCREEN_W+x)*4; pixels[i]=60;pixels[i+1]=0;pixels[i+2]=0;pixels[i+3]=255; }
            int hpW=(int)(barW*playerHP/100.0f);
            for (int y=barY;y<barY+barH;y++)
                for (int x=barX;x<barX+hpW;x++)
                { int i=(y*SCREEN_W+x)*4; pixels[i]=200;pixels[i+1]=0;pixels[i+2]=0;pixels[i+3]=255; }

            texture.update(pixels.data());
            window.draw(sprite);

            // Minimap — inchangé
            const int TILE = 6; // réduit car map plus grande
            for (int y=0;y<MAP_H;y++)
                for (int x=0;x<MAP_W;x++)
                {
                    sf::RectangleShape tile(sf::Vector2f(TILE-1,TILE-1));
                    tile.setPosition(sf::Vector2f(x*TILE,y*TILE));
                    tile.setFillColor(map[y][x]==1?sf::Color::White:sf::Color::Black);
                    window.draw(tile);
                }
            sf::CircleShape player(4);
            player.setPosition(sf::Vector2f(playerX*TILE-4,playerY*TILE-4));
            player.setFillColor(sf::Color::Red);
            window.draw(player);
            for (auto& e : enemies)
            {
                if (!e.alive) continue;
                sf::CircleShape dot(3);
                dot.setFillColor(sf::Color::Green);
                dot.setPosition(sf::Vector2f(e.x*TILE-3,e.y*TILE-3));
                window.draw(dot);
            }
            for (auto& p : projectiles)
            {
                if (!p.alive) continue;
                sf::CircleShape dot(2);
                dot.setFillColor(sf::Color::Yellow);
                dot.setPosition(sf::Vector2f(p.x*TILE-2,p.y*TILE-2));
                window.draw(dot);
            }

            // ── AJOUT : HUD vague + poisson ────────────────────────────────
            sf::Text waveText(font, "Vague " + std::to_string(currentWave), 20);
            waveText.setFillColor(sf::Color::White);
            waveText.setPosition(sf::Vector2f(SCREEN_W - 140, 10));
            window.draw(waveText);

            sf::Text ammoText(font, "Poisson: " + std::to_string(fishAmmo), 20);
            ammoText.setFillColor(sf::Color::Cyan);
            ammoText.setPosition(sf::Vector2f(SCREEN_W - 140, 38));
            window.draw(ammoText);

            // AJOUT : entre-vague — compte à rebours
            if (!waveActive)
            {
                sf::Text nextWave(font, "Prochaine vague dans " + std::to_string((int)waveStartTimer + 1) + "s", 22);
                nextWave.setFillColor(sf::Color::Yellow);
                nextWave.setPosition(sf::Vector2f(SCREEN_W/2 - 160, 20));
                window.draw(nextWave);
            }

            // AJOUT : indication frigo
            if (nearFridge)
            {
                sf::Text hint(font, "[E] Ouvrir le frigo", 20);
                hint.setFillColor(sf::Color::Yellow);
                hint.setPosition(sf::Vector2f(SCREEN_W/2 - 95, SCREEN_H/2 + 30));
                window.draw(hint);
            }

            if (playerHP <= 0) gameState = GAME_OVER;
            break;
        }

        // ── GAME OVER ─────────────────────────────────────────────────────
        case GAME_OVER:
        {
            window.clear(sf::Color::Black);
            sf::Text title(font, "GAME OVER", 60);
            title.setFillColor(sf::Color::Red);
            title.setPosition(sf::Vector2f(230, 180));
            window.draw(title);

            // AJOUT : affiche la vague atteinte
            sf::Text score(font, "Vague atteinte : " + std::to_string(currentWave), 28);
            score.setFillColor(sf::Color::White);
            score.setPosition(sf::Vector2f(250, 270));
            window.draw(score);

            sf::Text sub(font, "Appuie sur ESPACE pour recommencer", 24);
            sub.setFillColor(sf::Color(180, 180, 180));
            sub.setPosition(sf::Vector2f(170, 340));
            window.draw(sub);

            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Space))
            { resetGame(playerX, playerY, angle, playerHP, spawnTimer); gameState = PLAYING; }
            break;
        }
        } // switch

        window.display();
    }
    return 0;
}