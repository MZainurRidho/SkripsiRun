// Game runner bergaya Chrome-dino (single-file).
// Kompilasi dengan SDL2/SDL2_image/SDL2_ttf yang sesuai di sistem Anda.
// Contoh (PowerShell):
// g++ main.cpp -o kekDino -I".\SDL2\include" -I".\SDL2_image\include" -L".\SDL2\lib" -L".\SDL2_image\lib" -lSDL2 -lSDL2_image -lSDL2_ttf
// Salin DLL yang diperlukan ke folder exe saat menjalankan di Windows.

#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>

#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <random>
#include <cmath>
#include <algorithm>
#include <map>
#include <direct.h>

const int WINDOW_W = 800;
const int WINDOW_H = 300;

// ukuran jendela saat ini (diperbarui tiap frame)
static int gWindowW = WINDOW_W;
static int gWindowH = WINDOW_H;

// jeda awal (detik) sebelum rintangan mulai muncul
const float START_DELAY = 6.0f;

const float GRAVITY = 1200.0f; // px / s^2
float JUMP_VELOCITY = -950.0f; // px / s

struct TextureWrap {
	SDL_Texture* tex = nullptr;
	int w = 0, h = 0;
	~TextureWrap() { if (tex) SDL_DestroyTexture(tex); }
};

// ----- KONFIGURASI: atur posisi/ukuran aset dan pengaturan permainan -----
// Semua path relatif ke root proyek. Ubah sesuai kebutuhan.
int PLAYER_X = 80;                      // player X position (px)
int PLAYER_Y_OFFSET = 0;                // additional Y offset applied to player's base Y (px)
std::vector<std::string> PLAYER_FRAME_PATHS = {
	"assets/player1.png",
	"assets/player2.png",
	"assets/player3.png",
	"assets/player4.png",
	"assets/player5.png",
};
int PLAYER_W = 44;                     
int PLAYER_H = 47;                     
float ANIM_INTERVAL = 0.12f;           

std::string BG_PATH = "assets/bg.png"; 
int BG_X = 0, BG_Y = 0;                

std::vector<std::string> OBSTACLE_PATHS = { "assets/book.png", "assets/sir.png", "assets/revisi.png" };
int OB_W = 24;                         
int OB_H = 40;                         

float GAME_SPEED = 340.0f;             
float SPAWN_GAP_MIN = 1.0f;            
float SPAWN_GAP_MAX = 2.0f;            

// skala gambar: kalikan ukuran tekstur asli dengan nilai ini saat menggambar
float IMAGE_SCALE = 1.0f;

// Faktor ukuran awal (memperbesar pemain dan rintangan saat mulai)
const float INITIAL_SIZE_MULT = 2.0f; // 2x lebih besar


std::vector<SDL_FPoint> OBSTACLE_OFFSETS = { {0,0}, {0,0}, {0,-12} };

int OBSTACLE_Y_OFFSET = 12; // pixels

// Collision inset: shrink the collision rect by this many pixels on each side
int COLLISION_INSET = 35; // pixels — default increased from 6 to 8

// small white 1x1 texture used to draw solid rectangles when no texture is available
static SDL_Texture* gFillTex = nullptr;
static SDL_Texture* gBgTex = nullptr;
static int gBgW = 0, gBgH = 0;
static std::vector<SDL_Texture*> gPlayerFrames;
static std::vector<std::pair<int,int>> gPlayerSizes;
static std::vector<SDL_Texture*> gObstacleTextures;
static std::vector<std::pair<int,int>> gObstacleSizes;
// slide asset
static SDL_Texture* gSlideTex = nullptr;

// Konfigurasi slide (nunduk/merunduk)
const float SLIDE_DURATION = 0.7f; // durasi slide (detik)
const float SLIDE_HEIGHT_MULT = 0.5f; // tinggi pemain saat slide (% dari tinggi normal)
// Faktor gambar slide saat ditampilkan
const float SLIDE_SIZE_MULT = 1.5f; // skala gambar slide relatif ke kotak collision

// Skor dan status permainan
static int gScore = 0;
static bool gGameOver = false;
static std::string gGrade = "";
static int gFinalScore = 0;
static int gLevel = 1;

// progression config
const int POINTS_PER_OBSTACLE = 100;
const int LEVEL_BASE = 1000; // points required per level
const float SPEED_PER_LEVEL = 40.0f; // px/s per level
const float MIN_SPAWN_GAP_MIN = 0.4f;
const float MIN_SPAWN_GAP_MAX = 0.6f;

// Status menu utama
static bool gInMenu = true;
// Dimensi tombol Play (diposisikan di tengah panel)
const int MENU_BTN_W = 260;
const int MENU_BTN_H = 84;

// Close button (top-right) dims
const int CLOSE_BTN_W = 36;
const int CLOSE_BTN_H = 28;

// Font untuk rendering teks
static TTF_Font* gFont = nullptr;
static TTF_Font* gFontLarge = nullptr;
static TTF_Font* gFontSmall = nullptr;

// Audio (opsional). Taruh file WAV di `assets/theme.wav` dan `assets/jump.wav` jika ada.
const std::string BG_MUSIC_PATH = "assets/theme.wav";
const std::string JUMP_SOUND_PATH = "assets/jump.wav";

// Perangkat audio dan buffer untuk musik dan efek
static SDL_AudioDeviceID gBgDev = 0;
static Uint8* gBgBuf = nullptr; static Uint32 gBgLen = 0;
static SDL_AudioDeviceID gSfxDev = 0;
static Uint8* gJumpBuf = nullptr; static Uint32 gJumpLen = 0;

// Inisialisasi audio: muat WAV, buka device, antri musik latar
static void initAudio() {
	// load background WAV
	SDL_AudioSpec specBg;
	Uint8* wavBuf = nullptr; Uint32 wavLen = 0;
	if (SDL_LoadWAV(BG_MUSIC_PATH.c_str(), &specBg, &wavBuf, &wavLen)) {
		gBgBuf = (Uint8*)SDL_malloc(wavLen);
		if (gBgBuf) { memcpy(gBgBuf, wavBuf, wavLen); gBgLen = wavLen; }
		SDL_FreeWAV(wavBuf);
		std::cerr << "Audio: loaded BG '" << BG_MUSIC_PATH << "' " << gBgLen << " bytes\n";
		gBgDev = SDL_OpenAudioDevice(NULL, 0, &specBg, NULL, 0);
		if (gBgDev) {
			SDL_QueueAudio(gBgDev, gBgBuf, gBgLen);
			SDL_PauseAudioDevice(gBgDev, 0);
			std::cerr << "Audio: BG music started\n";
		} else {
			std::cerr << "Audio: failed to open BG device: " << SDL_GetError() << "\n";
		}
	} else {
		std::cerr << "Audio: failed to load '" << BG_MUSIC_PATH << "': " << SDL_GetError() << "\n";
	}

	// load jump SFX
	SDL_AudioSpec specSfx; wavBuf = nullptr; wavLen = 0;
	if (SDL_LoadWAV(JUMP_SOUND_PATH.c_str(), &specSfx, &wavBuf, &wavLen)) {
		gJumpBuf = (Uint8*)SDL_malloc(wavLen);
		if (gJumpBuf) { memcpy(gJumpBuf, wavBuf, wavLen); gJumpLen = wavLen; }
		SDL_FreeWAV(wavBuf);
		std::cerr << "Audio: loaded SFX '" << JUMP_SOUND_PATH << "' " << gJumpLen << " bytes\n";
		gSfxDev = SDL_OpenAudioDevice(NULL, 0, &specSfx, NULL, 0);
		if (gSfxDev) {
			SDL_PauseAudioDevice(gSfxDev, 0);
			std::cerr << "Audio: SFX device ready\n";
		} else {
			std::cerr << "Audio: failed to open SFX device: " << SDL_GetError() << "\n";
		}
	} else {
		std::cerr << "Audio: failed to load '" << JUMP_SOUND_PATH << "': " << SDL_GetError() << "\n";
	}
}

static void playJumpSound() {
	if (gSfxDev && gJumpBuf && gJumpLen > 0) {
		SDL_ClearQueuedAudio(gSfxDev);
		SDL_QueueAudio(gSfxDev, gJumpBuf, gJumpLen);
	}
}

static void restartMusic() {
	if (gBgDev && gBgBuf && gBgLen > 0) {
		SDL_ClearQueuedAudio(gBgDev);
		SDL_QueueAudio(gBgDev, gBgBuf, gBgLen);
	}
}

// Dipanggil tiap frame untuk menjaga musik latar loop (re-queue jika perlu)
static void maintainBgLoop() {
	if (gBgDev && gBgBuf && gBgLen > 0) {
		Uint32 queued = SDL_GetQueuedAudioSize(gBgDev);
		if (queued < gBgLen / 2) SDL_QueueAudio(gBgDev, gBgBuf, gBgLen);
	}
}


static SDL_Texture* loadTexture(SDL_Renderer* ren, const std::string& path, int &w, int &h) {
	// Muat gambar ke texture dan kembalikan ukuran aslinya
	if (!ren) return nullptr;
	SDL_Texture* t = IMG_LoadTexture(ren, path.c_str());
	if (!t) {
		std::cerr << "GAGAL: tidak dapat memuat '" << path << "' : " << IMG_GetError() << '\n';
		return nullptr;
	}
	int tw=0, th=0;
	if (SDL_QueryTexture(t, NULL, NULL, &tw, &th) == 0) { w = tw; h = th; }
	else { w = 0; h = 0; }
	std::cerr << "Muat: '" << path << "' -> " << w << "x" << h << '\n';
	return t;
}


struct Player {
	float x = 80, y = 0; // y is top
	float vy = 0;
	int w = 44, h = 47; // default size
	bool sliding = false;
	float slideTimer = 0.0f;
    bool downHeld = false;
	// Animation
	const std::vector<SDL_Texture*>* frames = nullptr; // pointer to global gPlayerFrames
	int animIndex = 0;
	float animTimer = 0.0f;
	bool jumping = false;

	void update(float dt) {
		// physics
		if (jumping) {
			vy += GRAVITY * dt;
			y += vy * dt;
			// if falling (vy > 0) switch to landing-prep frame (index 3) if available
			if (vy > 0 && frames && (int)frames->size() >= 4) animIndex = std::min(3, (int)frames->size()-1);
			if (onGround()) { y = gWindowH - h - 20 + PLAYER_Y_OFFSET; vy = 0; jumping = false; animIndex = 0; animTimer = 0.0f; }
		} else {
			// running animation
			animTimer += dt;
			if (frames && frames->size() >= 3) {
				if (animTimer >= ANIM_INTERVAL) { animTimer = 0.0f; animIndex = (animIndex + 1) % 3; }
			}
			
		}
		// sliding logic: keep sliding while downHeld, otherwise count down timer
		if (downHeld && onGround() && !jumping) {
			if (!sliding) {
				sliding = true;
				slideTimer = SLIDE_DURATION;
				// ensure player y is placed on ground base
				y = gWindowH - h - 20 + PLAYER_Y_OFFSET;
			} else {
				// reset timer to keep sliding while held
				slideTimer = SLIDE_DURATION;
			}
		} else {
			if (sliding) {
				slideTimer -= dt;
				if (slideTimer <= 0.0f) {
					sliding = false;
					slideTimer = 0.0f;
					// ensure player y is placed on ground after sliding
					y = gWindowH - h - 20 + PLAYER_Y_OFFSET;
				}
			}
		}
	}

	void jump() {
		if (!jumping && onGround() && !sliding) {
			jumping = true;
			vy = JUMP_VELOCITY;
			// jump frame (index 4 if available)
			if (frames && (int)frames->size() >= 5) animIndex = 4;
		}
	}

	bool onGround() const { return y >= gWindowH - h - 20 + PLAYER_Y_OFFSET - 0.001f; }

	SDL_Rect rect() const {
		// If sliding, shrink the collision rect vertically and keep bottom aligned
		if (sliding) {
			int drawH = (int)std::round(h * SLIDE_HEIGHT_MULT);
			int drawY = (int)std::round(y + (h - drawH));
			return SDL_Rect{ (int)std::round(x), drawY, w, drawH };
		}
		return SDL_Rect{ (int)std::round(x), (int)std::round(y), w, h };
	}

	void render(SDL_Renderer* ren) const {
		SDL_Rect dst = rect();
		// when sliding, prefer slide texture if available
		if (sliding && gSlideTex) {
			// draw the slide sprite larger than the collision rect (keep bottom aligned)
			int newW = (int)std::round(dst.w * SLIDE_SIZE_MULT);
			int newH = (int)std::round(dst.h * SLIDE_SIZE_MULT);
			int newX = dst.x - (newW - dst.w) / 2; // center horizontally around player
			int newY = dst.y - (newH - dst.h); // shift up so bottom stays aligned
			SDL_Rect drawDst = { newX, newY, newW, newH };
			SDL_RenderCopy(ren, gSlideTex, nullptr, &drawDst);
			return;
		}
		SDL_Texture* useTex = nullptr;
		if (frames && animIndex >= 0 && animIndex < (int)frames->size()) useTex = (*frames)[animIndex];
		if (useTex) SDL_RenderCopy(ren, useTex, nullptr, &dst);
		else if (gFillTex) SDL_RenderCopy(ren, gFillTex, nullptr, &dst);
	}
    
	void startSlide() {
		if (!sliding && onGround() && !jumping) {
			sliding = true;
			slideTimer = SLIDE_DURATION;
			// move player top so bottom stays aligned
			y = gWindowH - h - 20 + PLAYER_Y_OFFSET; // will be adjusted in rect()
		}
	}
	void stopSlide() {
		sliding = false; slideTimer = 0.0f; y = gWindowH - h - 20 + PLAYER_Y_OFFSET;
	}
};

struct Obstacle {
	float x = 0, y = 0; // posisi
	int w = 24, h = 40; // ukuran
	SDL_Texture* tex = nullptr;
	int type = 0; // indeks ke OBSTACLE_PATHS / OBSTACLE_OFFSETS
	bool passed = false; // sudah dilewati?

	void update(float dt, float speed) { x -= speed * dt; }

	SDL_Rect rect() const { return SDL_Rect{ (int)std::round(x), (int)std::round(y), w, h }; }

	void render(SDL_Renderer* ren) const {
		if (tex) { SDL_Rect dst = rect(); SDL_RenderCopy(ren, tex, nullptr, &dst); }
		else { SDL_Rect dstf = rect(); if (gFillTex) SDL_RenderCopy(ren, gFillTex, nullptr, &dstf); }
	}
};

static bool rectsIntersect(const SDL_Rect &a, const SDL_Rect &b) {
	// cek tumpang tindih dua kotak (AABB)
	return !(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
}

static SDL_Rect insetRect(const SDL_Rect &r, int inset) {
	// kembalikan kotak yang disusutkan (dipakai untuk mengurangi sensitivitas collision)
	SDL_Rect out = r;
	out.x += inset; out.y += inset;
	out.w -= inset * 2; out.h -= inset * 2;
	if (out.w < 0) out.w = 0;
	if (out.h < 0) out.h = 0;
	return out;
}

// Hitung grade berdasarkan skor
static std::string calculateGrade(int score) {
	if (score >= 2501) return "A - CUMLAUDE!";
	else if (score >= 1001) return "B - LULUS REVISI";
	else return "C - MENGULANG";
}

// Gambar rectangle solid (dipakai untuk UI)
static void renderFilledRect(SDL_Renderer* ren, const SDL_Rect &r, Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha) {
	if (!gFillTex) return;
	SDL_SetTextureColorMod(gFillTex, red, green, blue);
	SDL_SetTextureAlphaMod(gFillTex, alpha);
	SDL_RenderCopy(ren, gFillTex, nullptr, &r);
	SDL_SetTextureColorMod(gFillTex, 255, 255, 255);
	SDL_SetTextureAlphaMod(gFillTex, 255);
}

// Render teks sederhana menggunakan SDL_ttf
static void renderText(SDL_Renderer* ren, TTF_Font* font, const std::string& text, int x, int y, SDL_Color color) {
	if (!font || text.empty()) return;
	SDL_Surface* surface = TTF_RenderText_Blended(font, text.c_str(), color);
	if (!surface) return;
	SDL_Texture* texture = SDL_CreateTextureFromSurface(ren, surface);
	if (texture) {
		SDL_Rect dst = {x, y, surface->w, surface->h};
		SDL_RenderCopy(ren, texture, nullptr, &dst);
		SDL_DestroyTexture(texture);
	}
	SDL_FreeSurface(surface);
}

int main(int argc, char** argv) {
	(void)argc; (void)argv;

	// Debug: tampilkan driver video/audio yang dipakai (bila perlu)
	const char* dbg_vid = std::getenv("SDL_VIDEODRIVER");
	const char* dbg_aud = std::getenv("SDL_AUDIODRIVER");
	std::cerr << "DEBUG: SDL_VIDEODRIVER=" << (dbg_vid ? dbg_vid : "(null)")
			  << " SDL_AUDIODRIVER=" << (dbg_aud ? dbg_aud : "(null)") << '\n';

	int sret = SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
	if (sret != 0) {
		const char* serr = SDL_GetError();
		std::cerr << "SDL_Init returned " << sret << "; SDL_GetError(): \""
				  << (serr ? serr : "") << "\" len=" << (serr ? (int)std::strlen(serr) : 0) << '\n';
		return 1;
	}

	// Inisialisasi SDL_ttf untuk teks
	if (TTF_Init() < 0) {
		std::cerr << "TTF_Init failed: " << TTF_GetError() << '\n';
		SDL_Quit();
		return 1;
	}

	// Load fonts (try to use system font or embedded)
	// Try common Windows font path first
	gFontLarge = TTF_OpenFont("C:\\Windows\\Fonts\\arial.ttf", 48);
	gFont = TTF_OpenFont("C:\\Windows\\Fonts\\arial.ttf", 28);
	gFontSmall = TTF_OpenFont("C:\\Windows\\Fonts\\arial.ttf", 20);
	
	if (!gFont || !gFontLarge || !gFontSmall) {
		std::cerr << "Warning: Could not load arial.ttf, trying alternatives...\n";
		// Try alternative fonts
		if (!gFontLarge) gFontLarge = TTF_OpenFont("C:\\Windows\\Fonts\\arialbd.ttf", 48);
		if (!gFont) gFont = TTF_OpenFont("C:\\Windows\\Fonts\\arialbd.ttf", 28);
		if (!gFontSmall) gFontSmall = TTF_OpenFont("C:\\Windows\\Fonts\\arialbd.ttf", 20);
	}
	
	if (!gFont) {
		std::cerr << "Failed to load any font: " << TTF_GetError() << '\n';
		std::cerr << "Game will continue but text may not display properly.\n";
	}

	// Buat window + renderer (mulai fullscreen desktop)
	SDL_Window* window = SDL_CreateWindow("kekDino",
		SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
		WINDOW_W, WINDOW_H,
		SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_RESIZABLE);
	if (!window) {
		std::cerr << "CreateWindow failed: " << SDL_GetError() << '\n';
		SDL_Quit();
		return 1;
	}
	SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!renderer) {
		std::cerr << "CreateRenderer failed: " << SDL_GetError() << '\n';
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 1;
	}

	// buat texture 1x1 putih untuk menggambar rectangle solid (UI)
	gFillTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STATIC, 1, 1);
	if (gFillTex) {
		uint32_t px = 0xFFFFFFFFu;
		SDL_UpdateTexture(gFillTex, nullptr, &px, 4);
		SDL_SetTextureBlendMode(gFillTex, SDL_BLENDMODE_BLEND);
	}

	// Muat tekstur gambar (jika tidak ada, program akan menggambar kotak sederhana)
	Player player;
	// get current window size (fullscreen desktop will set actual size)
	SDL_GetWindowSize(window, &gWindowW, &gWindowH);

	// load background
	int tw=0, th=0;
	gBgTex = loadTexture(renderer, BG_PATH, tw, th);
	if (gBgTex) { gBgW = tw; gBgH = th; }

	// load player frames (store sizes)
	gPlayerFrames.clear(); gPlayerSizes.clear();
	for (const auto &p : PLAYER_FRAME_PATHS) {
		int pw=0, ph=0;
		SDL_Texture* ft = loadTexture(renderer, p, pw, ph);
		gPlayerFrames.push_back(ft);
		gPlayerSizes.emplace_back(pw, ph);
	}
	// load slide texture if present
	int sw=0, sh=0;
	gSlideTex = loadTexture(renderer, "assets/slide.png", sw, sh);
	player.frames = &gPlayerFrames;
	// prefer actual texture size if available, otherwise fallback to config
	if (!gPlayerSizes.empty() && gPlayerSizes[0].first > 0 && gPlayerSizes[0].second > 0) {
		player.w = (int)std::round(gPlayerSizes[0].first * IMAGE_SCALE * 0.2f * INITIAL_SIZE_MULT); // 5x smaller then apply initial mult
		player.h = (int)std::round(gPlayerSizes[0].second * IMAGE_SCALE * 0.2f * INITIAL_SIZE_MULT);
	} else {
		player.w = (int)std::round(PLAYER_W * IMAGE_SCALE * 0.2f * INITIAL_SIZE_MULT);
		player.h = (int)std::round(PLAYER_H * IMAGE_SCALE * 0.2f * INITIAL_SIZE_MULT);
	}
	player.x = (float)PLAYER_X;
	player.y = (float)(gWindowH - player.h - 20 + PLAYER_Y_OFFSET);

	// load obstacle textures (store sizes). Try fallback for common filename mismatch (book/books)
	gObstacleTextures.clear(); gObstacleSizes.clear();
	for (const auto &p : OBSTACLE_PATHS) {
		int ow=0, oh=0;
		SDL_Texture* ot = loadTexture(renderer, p, ow, oh);
		if (!ot) {
			// try simple fallback: replace "book.png" <-> "books.png"
			std::string alt = p;
			if (p.find("book.png") != std::string::npos) {
				alt = p;
				alt.replace(p.find("book.png"), strlen("book.png"), "books.png");
			} else if (p.find("books.png") != std::string::npos) {
				alt = p;
				alt.replace(p.find("books.png"), strlen("books.png"), "book.png");
			}
			if (alt != p) {
				int aow=0, aoh=0;
				SDL_Texture* at = loadTexture(renderer, alt, aow, aoh);
				if (at) { ot = at; ow = aow; oh = aoh; std::cerr << "Fallback: menggunakan '" << alt << "' untuk '" << p << "'\n"; }
			}
		}
		if (!ot) std::cerr << "Warning: obstacle texture '" << p << "' tidak ditemukan atau gagal dimuat.\n";
		gObstacleTextures.push_back(ot);
		gObstacleSizes.emplace_back(ow, oh);
	}

	// initialize audio (loads WAVs and starts bg music if present)
	initAudio();
	// Pause background music while in menu until player starts
	if (gBgDev) SDL_PauseAudioDevice(gBgDev, 1);

	std::vector<Obstacle> obstacles;

	auto clk = std::chrono::high_resolution_clock::now();
	bool running = true;
	float gameSpeed = GAME_SPEED; // px/s (use configured base)
	std::mt19937 rng((unsigned)std::chrono::system_clock::now().time_since_epoch().count());
	std::uniform_real_distribution<float> gapDist(SPAWN_GAP_MIN, SPAWN_GAP_MAX);
	float spawnTimer = 0.0f;
	float elapsedSinceStart = 0.0f;
	// helper: set ulang status permainan (dipanggil saat mati atau restart)
	auto resetGame = [&](void) {
		obstacles.clear();
		player.vy = 0.0f; player.jumping = false; player.animIndex = 0; player.animTimer = 0.0f;
		player.x = (float)PLAYER_X;
		player.y = (float)(gWindowH - player.h - 20 + PLAYER_Y_OFFSET);
		spawnTimer = gapDist(rng);
		elapsedSinceStart = 0.0f;
		gameSpeed = GAME_SPEED; // reset speed to configured base
		gScore = 0;
		gGameOver = false;
		// ensure menu state cleared when resetting from menu start
		gInMenu = false;
		// restart background music when player loses
		restartMusic();
		std::cerr << "\n==> Game Restarted! Good luck!\n\n";
	};

	// helper: mulai permainan dari menu
	auto startGame = [&]() {
		gInMenu = false;
		resetGame();
		if (gBgDev) SDL_PauseAudioDevice(gBgDev, 0);
	};

	while (running) {
		auto now = std::chrono::high_resolution_clock::now();
		float dt = std::chrono::duration<float>(now - clk).count();
		clk = now;
		if (dt > 0.05f) dt = 0.05f;

		// Tangani event input
		SDL_Event e;
		while (SDL_PollEvent(&e)) {
			if (e.type == SDL_QUIT) { running = false; }
			else if (e.type == SDL_MOUSEBUTTONDOWN) {
				// Close button (top-right): allow user to click to exit game
				int cx = gWindowW - CLOSE_BTN_W - 10;
				int cy = 10;
				int mx = e.button.x; int my = e.button.y;
				if (mx >= cx && mx <= cx + CLOSE_BTN_W && my >= cy && my <= cy + CLOSE_BTN_H) {
					running = false;
					break; // exit event loop
				}

				// Menu: click Play button to start
				if (gInMenu) {
					// use same panel/button coordinates as render code
					int panelW = 560, panelH = 320;
					int panelX = gWindowW/2 - panelW/2;
					int panelY = gWindowH/2 - panelH/2;
					SDL_Rect btnBox = { panelX + panelW/2 - 120, panelY + panelH - 92, 240, 56 };
					if (mx >= btnBox.x && mx <= btnBox.x + btnBox.w && my >= btnBox.y && my <= btnBox.y + btnBox.h) {
						startGame();
					}
				} else if (gGameOver) {
					resetGame();
				}
			}
			else if (e.type == SDL_KEYDOWN) {
				// keydown handlers: SPACE/up = jump, down = slide
				// If in menu, SPACE or P starts the game
				if (gInMenu && (e.key.keysym.sym == SDLK_SPACE || e.key.keysym.sym == SDLK_p)) {
					startGame();
					continue;
				}
				if (e.key.keysym.sym == SDLK_SPACE) {
					if (gGameOver) resetGame(); else { player.jump(); playJumpSound(); }
				} else if (e.key.keysym.sym == SDLK_UP) {
					// up arrow jumps
					if (!gGameOver) { player.jump(); playJumpSound(); }
				} else if (e.key.keysym.sym == SDLK_DOWN) {
					// start slide (mark down held so slide persists while key is held)
					if (!gGameOver) { player.downHeld = true; player.startSlide(); }
				} else if (e.key.keysym.sym == SDLK_i) {
					JUMP_VELOCITY -= 20.0f; // make jump stronger (more negative)
					std::cerr << "Kontrol: JUMP_VELOCITY sekarang " << JUMP_VELOCITY << '\n';
				} else if (e.key.keysym.sym == SDLK_k) {
					JUMP_VELOCITY += 20.0f; // make jump weaker
					std::cerr << "Kontrol: JUMP_VELOCITY sekarang " << JUMP_VELOCITY << '\n';
				} else if (e.key.keysym.sym == SDLK_j) {
					PLAYER_X = std::max(0, PLAYER_X - 8);
					player.x = (float)PLAYER_X;
					std::cerr << "Kontrol: PLAYER_X sekarang " << PLAYER_X << '\n';
				} else if (e.key.keysym.sym == SDLK_l) {
					PLAYER_X = PLAYER_X + 8;
					player.x = (float)PLAYER_X;
					std::cerr << "Kontrol: PLAYER_X sekarang " << PLAYER_X << '\n';
				} else if (e.key.keysym.sym == SDLK_u) {
					PLAYER_Y_OFFSET -= 4; player.y = (float)(gWindowH - player.h - 20 + PLAYER_Y_OFFSET);
					std::cerr << "Kontrol: PLAYER_Y_OFFSET sekarang " << PLAYER_Y_OFFSET << '\n';
				} else if (e.key.keysym.sym == SDLK_o) {
					PLAYER_Y_OFFSET += 4; player.y = (float)(gWindowH - player.h - 20 + PLAYER_Y_OFFSET);
					std::cerr << "Kontrol: PLAYER_Y_OFFSET sekarang " << PLAYER_Y_OFFSET << '\n';
				} else if (e.key.keysym.sym == SDLK_MINUS || e.key.keysym.sym == SDLK_KP_MINUS) {
					IMAGE_SCALE = std::max(0.1f, IMAGE_SCALE - 0.1f);
					std::cerr << "Kontrol: IMAGE_SCALE sekarang " << IMAGE_SCALE << '\n';
				} else if (e.key.keysym.sym == SDLK_EQUALS || e.key.keysym.sym == SDLK_PLUS || e.key.keysym.sym == SDLK_KP_PLUS) {
					IMAGE_SCALE = IMAGE_SCALE + 0.1f;
					std::cerr << "Kontrol: IMAGE_SCALE sekarang " << IMAGE_SCALE << '\n';
				} else if (e.key.keysym.sym == SDLK_LEFTBRACKET) {
					// decrease inset (more sensitive)
					COLLISION_INSET = std::max(0, COLLISION_INSET - 1);
					std::cerr << "Kontrol: COLLISION_INSET sekarang " << COLLISION_INSET << '\n';
				} else if (e.key.keysym.sym == SDLK_RIGHTBRACKET) {
					// increase inset (less sensitive)
					COLLISION_INSET = COLLISION_INSET + 1;
					std::cerr << "Kontrol: COLLISION_INSET sekarang " << COLLISION_INSET << '\n';
				} else if (e.key.keysym.sym == SDLK_COMMA) {
					// move obstacles up (reduce offset)
					OBSTACLE_Y_OFFSET = OBSTACLE_Y_OFFSET - 1;
					player.y = (float)(gWindowH - player.h - 20 + PLAYER_Y_OFFSET);
					std::cerr << "Kontrol: OBSTACLE_Y_OFFSET sekarang " << OBSTACLE_Y_OFFSET << '\n';
				} else if (e.key.keysym.sym == SDLK_PERIOD) {
					// move obstacles down (increase offset)
					OBSTACLE_Y_OFFSET = OBSTACLE_Y_OFFSET + 1;
					player.y = (float)(gWindowH - player.h - 20 + PLAYER_Y_OFFSET);
					std::cerr << "Kontrol: OBSTACLE_Y_OFFSET sekarang " << OBSTACLE_Y_OFFSET << '\n';
				}
			} else if (e.type == SDL_KEYUP) {
				if (e.key.keysym.sym == SDLK_DOWN) {
					// release down-held state and stop sliding
					player.downHeld = false;
					if (!gGameOver) player.stopSlide();
				}
			}
		}

		// Update game (hanya saat belum game over)
		if (!gGameOver) {
			player.update(dt);
			for (auto &ob : obstacles) ob.update(dt, gameSpeed);

			// Award points when player successfully passes obstacles
			for (auto &ob : obstacles) {
				if (!ob.passed && (ob.x + ob.w) < player.x) {
					ob.passed = true;
					gScore += POINTS_PER_OBSTACLE;
					std::cerr << "Lewat obstacle: +" << POINTS_PER_OBSTACLE << " pts -> " << gScore << "\n";
					// Check level up
					while (gScore >= gLevel * LEVEL_BASE) {
						gLevel += 1;
						gameSpeed += SPEED_PER_LEVEL;
						if (gameSpeed > 1000.0f) gameSpeed = 1000.0f;
						// Tweak spawn gaps to increase frequency, clamp to minimums
						SPAWN_GAP_MIN = std::max(MIN_SPAWN_GAP_MIN, SPAWN_GAP_MIN - 0.08f);
						SPAWN_GAP_MAX = std::max(MIN_SPAWN_GAP_MAX, SPAWN_GAP_MAX - 0.12f);
						std::cerr << "LEVEL UP! Level=" << gLevel << " Speed=" << (int)gameSpeed << "\n";
					}
				}
			}

			// Scoring: increment score based on distance traveled
			if (elapsedSinceStart >= START_DELAY) {
				gScore += (int)(gameSpeed * dt * 0.1f); // 1 point per ~10 pixels
			}

			// Speed progression: increase speed every 500 points
			if (gScore > 0 && gScore % 500 < (int)(gameSpeed * dt * 0.1f)) {
				gameSpeed += 20.0f; // increase by 20 px/s
				if (gameSpeed > 600.0f) gameSpeed = 600.0f; // cap at 600
			}
		}

		// update current window size in case of resize/fullscreen
		SDL_GetWindowSize(window, &gWindowW, &gWindowH);
		// remove offscreen
		if (!gGameOver) {
			obstacles.erase(std::remove_if(obstacles.begin(), obstacles.end(), [](const Obstacle &o){ return o.x + o.w < -50; }), obstacles.end());
		}

		// Spawn rintangan (hormati jeda awal)
		if (!gGameOver) elapsedSinceStart += dt;
		if (!gGameOver) spawnTimer -= dt;
		if (!gGameOver && spawnTimer <= 0.0f && elapsedSinceStart >= START_DELAY) {
			Obstacle o;
			// set spawn X at right edge of current window
			o.x = (float)gWindowW + 10.0f;
			// size from texture (use 5x smaller scaling)
				if (!gObstacleTextures.empty()) {
					std::uniform_int_distribution<int> di(0, (int)gObstacleTextures.size()-1);
					int idx = di(rng);
					o.type = idx;
					o.tex = gObstacleTextures[idx];
					if (idx >= 0 && idx < (int)gObstacleSizes.size() && gObstacleSizes[idx].first > 0) {
						o.w = (int)std::round(gObstacleSizes[idx].first * IMAGE_SCALE * 0.2f * INITIAL_SIZE_MULT);
						o.h = (int)std::round(gObstacleSizes[idx].second * IMAGE_SCALE * 0.2f * INITIAL_SIZE_MULT);
					} else {
						o.w = (int)std::round(OB_W * IMAGE_SCALE * 0.2f * INITIAL_SIZE_MULT);
						o.h = (int)std::round(OB_H * IMAGE_SCALE * 0.2f * INITIAL_SIZE_MULT);
					}
					// position Y after size known; allow small per-obstacle offset (use OBSTACLE_OFFSETS)
					float offY = 0.0f;
					if (o.type >= 0 && o.type < (int)OBSTACLE_OFFSETS.size()) offY = OBSTACLE_OFFSETS[o.type].y;
					o.y = (float)(gWindowH - o.h - 20 + OBSTACLE_Y_OFFSET + offY);
				} else {
					o.w = (int)std::round(OB_W * IMAGE_SCALE * 0.2f);
					o.h = (int)std::round(OB_H * IMAGE_SCALE * 0.2f);
					o.tex = nullptr;
					o.type = 0;
					o.y = (float)(gWindowH - o.h - 20 + OBSTACLE_Y_OFFSET);
				}
			obstacles.push_back(o);
			// ensure a minimum time gap so obstacles don't spawn too close; include travel time for widths
			float extra = (player.w + o.w) / std::max(1.0f, gameSpeed);
			spawnTimer = gapDist(rng) + extra;
		}

		// Deteksi tabrakan (pakai kotak inset agar tidak terlalu sensitif)
		if (!gGameOver) {
			SDL_Rect playerRect = player.rect();
			SDL_Rect pr = insetRect(playerRect, COLLISION_INSET);
			// determine whether player is actually low enough (ducking/sliding)
			bool playerLow = (playerRect.h <= (int)std::round(player.h * SLIDE_HEIGHT_MULT) + 2) || player.sliding;
			for (auto &o : obstacles) {
				// If this obstacle is the 'revisi' type (index 2) and player is low/ducking,
				// consider it safe (ducking/sliding passes underneath).
				if (o.type == 2 && playerLow) continue;
				SDL_Rect orc = insetRect(o.rect(), COLLISION_INSET);
				// For revisi (type 2) this obstacle should be ducked under: only the bottom
				// portion should collide so a running (standing) player will hit it, but a
				// sliding player (shorter collision rect) will pass safely underneath.
				if (o.type == 2) {
					// reduce the colliding bottom slice so sliding safely passes underneath
					int bottomH = std::max(6, (int)std::round(8.0f * INITIAL_SIZE_MULT));
					if (orc.h > bottomH) {
						orc.y = orc.y + (orc.h - bottomH);
						orc.h = bottomH; // keep bottom slice only
					}
				}
				// For sir.png (type 1) reduce colliding area so hits are less sensitive
				if (o.type == 1) {
					int extraInset = std::max(6, (int)std::round(6.0f * INITIAL_SIZE_MULT));
					// shrink horizontally and a bit vertically to avoid pre-mature collision
					orc.x += extraInset;
					orc.w = std::max(0, orc.w - extraInset * 2);
					orc.h = std::max(0, orc.h - extraInset / 2);
				}
				if (rectsIntersect(pr, orc)) {
					// trigger Game Over
					gGameOver = true;
					gFinalScore = gScore;
					gGrade = calculateGrade(gScore);
					std::cerr << "GAME OVER! Skor: " << gFinalScore << " Nilai: " << gGrade << "\n";
					break;
				}
			}
		}


		// Render (gambar tiap frame)
		SDL_SetRenderDrawColor(renderer, 0xEE, 0xEE, 0xEE, 255);
		SDL_RenderClear(renderer);

		// background (draw full-screen)
		if (gBgTex) {
			SDL_Rect bgDst = { 0, 0, gWindowW, gWindowH };
			SDL_RenderCopy(renderer, gBgTex, nullptr, &bgDst);
		}

		// ground
		SDL_Rect groundRect = {0, gWindowH - 20, gWindowW, 20};
		if (gFillTex) {
			SDL_SetTextureColorMod(gFillTex, 0x99, 0x99, 0x99);
			SDL_RenderCopy(renderer, gFillTex, nullptr, &groundRect);
		}

		player.render(renderer);
		for (auto &o : obstacles) o.render(renderer);

		// Jika sedang di menu, tampilkan panel instruksi dan tombol Play
		if (gInMenu) {
			// Overlay semi-transparan
			SDL_Rect overlay = {0, 0, gWindowW, gWindowH};
			renderFilledRect(renderer, overlay, 0, 0, 0, 160);

			int panelW = 560, panelH = 320;
			int panelX = gWindowW/2 - panelW/2;
			int panelY = gWindowH/2 - panelH/2;

			// Border putih
			SDL_Rect border = { panelX - 6, panelY - 6, panelW + 12, panelH + 12 };
			renderFilledRect(renderer, border, 255, 255, 255, 255);

			// Latar panel gelap
			SDL_Rect panel = { panelX, panelY, panelW, panelH };
			renderFilledRect(renderer, panel, 26, 34, 28, 255);

			// Bar judul (hijau)
			SDL_Rect titleBar = { panelX, panelY, panelW, 72 };
			renderFilledRect(renderer, titleBar, 60, 180, 80, 255);

			if (gFontLarge && gFont && gFontSmall) {
				// Game title
				renderText(renderer, gFontLarge, "=====Skripsi Run=====", panelX + 20, panelY + 18, {255,255,255,255});

				// Controls and instructions
				renderText(renderer, gFont, "Press SPACE or Click PLAY to start", panelX + 24, panelY + 96, {200, 230, 200, 255});
				renderText(renderer, gFontSmall, "Jump: Space / Up", panelX + 24, panelY + 140, {200, 200, 200, 255});
				renderText(renderer, gFontSmall, "Slide: Down (hold)", panelX + 24, panelY + 164, {200, 200, 200, 255});

				// Hint
				renderText(renderer, gFontSmall, "+100 pts per obstacle passed", panelX + 24, panelY + 196, {180, 220, 180, 255});
			}

			// Play button (green tinted)
			SDL_Rect btnBox = { panelX + panelW/2 - 120, panelY + panelH - 92, 240, 56 };
			renderFilledRect(renderer, btnBox, 40, 140, 70, 255);
			SDL_Rect btnBorder = { btnBox.x - 3, btnBox.y - 3, btnBox.w + 6, btnBox.h + 6 };
			renderFilledRect(renderer, btnBorder, 100, 220, 140, 140);
			if (gFont) renderText(renderer, gFont, "PLAY", btnBox.x + btnBox.w/2 - 20, btnBox.y + 12, {255,255,255,255});

			SDL_RenderPresent(renderer);
			SDL_Delay(10);
			continue;
		}

		// Tampilkan HUD skor (pojok kiri atas)
		if (!gGameOver && gFillTex) {
			// Score background (larger to fit bigger text)
			SDL_Rect scoreBg = {10, 12, 260, 70};
			renderFilledRect(renderer, scoreBg, 0, 0, 0, 180);
			SDL_Rect scoreBorder = {8, 8, 264, 74};
			renderFilledRect(renderer, scoreBorder, 100, 200, 255, 150);
			renderFilledRect(renderer, scoreBg, 0, 0, 0, 200);

			if (gFont) {
				std::string scoreText = "SCORE: " + std::to_string(gScore);
				// bigger score text, slightly lower inside panel
				renderText(renderer, gFont, scoreText, 20, 18, {150, 255, 150, 255});
				// Level and progress using smaller font
				std::string levelText = "LEVEL: " + std::to_string(gLevel);
				renderText(renderer, gFontSmall, levelText, 20, 44, {200, 200, 255, 255});
				int prog = gScore % LEVEL_BASE;
				std::string progText = std::to_string(prog) + "/" + std::to_string(LEVEL_BASE);
				renderText(renderer, gFontSmall, progText, 140, 44, {255, 220, 120, 255});
				// Speed display
				std::string spdText = "SPD: " + std::to_string((int)gameSpeed) + " px/s";
				renderText(renderer, gFontSmall, spdText, 20, 62, {200, 200, 200, 255});
			}
			
			// Cetak skor ke terminal tiap 100 poin (log)
			static int lastPrintedScore = 0;
			if (gScore / 100 > lastPrintedScore / 100) {
				std::cerr << "Skor: " << gScore << " | Kecepatan: " << (int)gameSpeed << " px/s\n";
				lastPrintedScore = gScore;
			}
		}

		// Tampilkan layar Game Over
		if (gGameOver && gFillTex) {
			// Semi-transparent overlay
			SDL_Rect overlay = {0, 0, gWindowW, gWindowH};
			renderFilledRect(renderer, overlay, 0, 0, 0, 200);

			// Panel Game Over
			int panelW = 500, panelH = 320;
			int panelX = gWindowW/2 - panelW/2;
			int panelY = gWindowH/2 - panelH/2;
			
			// White border
			SDL_Rect border = {panelX - 5, panelY - 5, panelW + 10, panelH + 10};
			renderFilledRect(renderer, border, 255, 255, 255, 255);
			
			// Dark background
			SDL_Rect panel = {panelX, panelY, panelW, panelH};
			renderFilledRect(renderer, panel, 30, 30, 40, 255);

			// Title bar
			SDL_Rect titleBar = {panelX, panelY, panelW, 70};
			renderFilledRect(renderer, titleBar, 200, 50, 50, 255);

			if (gFontLarge && gFont && gFontSmall) {
				// Title: "GAME OVER"
				renderText(renderer, gFontLarge, "GAME OVER", panelX + 90, panelY + 15, {255, 255, 255, 255});

				// Score
				std::string scoreText = "Score: " + std::to_string(gFinalScore);
				renderText(renderer, gFont, scoreText, panelX + 40, panelY + 100, {100, 255, 100, 255});

				// Grade with color
				SDL_Color gradeColor;
				if (gGrade.find("A") == 0) {
					gradeColor = {80, 255, 80, 255}; // Green
				} else if (gGrade.find("B") == 0) {
					gradeColor = {255, 220, 80, 255}; // Yellow
				} else {
					gradeColor = {255, 80, 80, 255}; // Red
				}
				renderText(renderer, gFont, "Grade: " + gGrade, panelX + 40, panelY + 150, gradeColor);

				// Restart instruction
				renderText(renderer, gFontSmall, "Click Mouse or Press SPACE to Restart", 
						   panelX + 50, panelY + 220, {200, 200, 200, 255});
			}
			
			// Restart button
			SDL_Rect btnBox = {panelX + 150, panelY + 260, 200, 45};
			renderFilledRect(renderer, btnBox, 60, 180, 60, 255);
			SDL_Rect btnBorder = {btnBox.x - 2, btnBox.y - 2, btnBox.w + 4, btnBox.h + 4};
			renderFilledRect(renderer, btnBorder, 100, 220, 100, 255);
			renderFilledRect(renderer, btnBox, 60, 180, 60, 255);
			
			if (gFont) {
				renderText(renderer, gFont, "RESTART", panelX + 185, panelY + 270, {255, 255, 255, 255});
			}

			// Display info in terminal once
			static bool displayedOnce = false;
			if (!displayedOnce) {
				std::cerr << "\n========== GAME OVER ==========\n";
				std::cerr << "Skor Akhir: " << gFinalScore << "\n";
				std::cerr << "Nilai: " << gGrade << "\n";
				std::cerr << "Klik MOUSE atau SPACE untuk restart\n";
				std::cerr << "==============================\n\n";
				displayedOnce = true;
			}
		}

		// Draw Close button (top-right)
		{
			int cx = gWindowW - CLOSE_BTN_W - 10;
			int cy = 10;
			SDL_Rect closeBorder = { cx - 2, cy - 2, CLOSE_BTN_W + 4, CLOSE_BTN_H + 4 };
			renderFilledRect(renderer, closeBorder, 255, 255, 255, 120);
			SDL_Rect closeRect = { cx, cy, CLOSE_BTN_W, CLOSE_BTN_H };
			renderFilledRect(renderer, closeRect, 200, 60, 60, 255);
			if (gFontSmall) renderText(renderer, gFontSmall, "X", cx + CLOSE_BTN_W/2 - 6, cy + 4, {255,255,255,255});
		}

		SDL_RenderPresent(renderer);

		// simple FPS cap ~60
		maintainBgLoop();
		SDL_Delay(16);
	}

	// cleanup
	SDL_DestroyRenderer(renderer);
	SDL_DestroyWindow(window);
	if (gFillTex) SDL_DestroyTexture(gFillTex);
	if (gBgTex) SDL_DestroyTexture(gBgTex);
	for (auto t : gPlayerFrames) if (t) SDL_DestroyTexture(t);
	for (auto t : gObstacleTextures) if (t) SDL_DestroyTexture(t);

	// audio cleanup
	if (gBgDev) { SDL_CloseAudioDevice(gBgDev); gBgDev = 0; }
	if (gBgBuf) { SDL_free(gBgBuf); gBgBuf = nullptr; gBgLen = 0; }
	if (gSfxDev) { SDL_CloseAudioDevice(gSfxDev); gSfxDev = 0; }
	if (gJumpBuf) { SDL_free(gJumpBuf); gJumpBuf = nullptr; gJumpLen = 0; }

	// font cleanup
	if (gFontLarge) TTF_CloseFont(gFontLarge);
	if (gFont) TTF_CloseFont(gFont);
	if (gFontSmall) TTF_CloseFont(gFontSmall);
	TTF_Quit();

	SDL_Quit();
	return 0;
}