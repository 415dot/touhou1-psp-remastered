#pragma once

#include <cstdint>

#include "maths.hpp"
#include "playfield.hpp"
#include "stage_data.hpp"

// The rules of Touhou 1. Nothing in here knows about the PSP or draws anything.
// [step] plays one frame, and everything the screen shows can be read afterwards.
// A name that ends in "_before" is the same thing one frame earlier.

enum class Rank : uint8_t { EASY, NORMAL, HARD, LUNATIC };
enum class Route : uint8_t { NONE, MAKAI, JIGOKU };

enum Key : uint8_t {
	KEY_LEFT = 0x01,
	KEY_RIGHT = 0x02,
	KEY_SHOT = 0x04,
	KEY_STRIKE = 0x08, // swings the rod, or slides together with a direction
	KEY_BOMB = 0x10,
};

enum Sound : uint8_t {
	SOUND_SHOT = 1,
	SOUND_CARD = 2,
	SOUND_BOSS_HIT = 3,
	SOUND_ROUTE = 4,
	SOUND_MISS = 5, // also when a boss is defeated
	SOUND_BOSS_CHARGE = 6,
	SOUND_LASER = 7,
	SOUND_BOMB_SIGNS = 8, // also when SinGyoku starts to spin
	SOUND_BOMB = 9,
	SOUND_BOSS_ACTION = 10,
	SOUND_SLIDE = 11, // also for every combo move
	SOUND_MISSILE = 12,
	SOUND_ITEM = 15, // also for an extra life
	SOUND_PELLET_SHOT = 16,
	SOUND_HARRY_UP = 17,
};

// What a run takes from one stage to the next. The Resume save is made of it.
struct Progress {
	static constexpr int LIVES_START = 4;
	static constexpr int LIVES_MAX = 6;
	static constexpr int BOMBS_START = 1;
	static constexpr int BOMBS_MAX = 5;
	static constexpr int SCENES_IN_RUN = 4;

	int32_t stage = 0; // within all 20
	int32_t score = 0;
	int32_t score_highest = 0;
	int32_t extends = 0; // how many the score has earned
	int32_t lives = LIVES_START; // counts the current one as 0
	int32_t bombs = BOMBS_START;
	int32_t continue_bombs = BOMBS_START; // she gets this many after a continue
	int32_t pellet_speed = 0; // added to every new pellet, in 40ths of its speed
	int32_t point_value = 0; // of the last point item
	int32_t continues = 0;
	int32_t scene_continues[SCENES_IN_RUN] = {};
	uint32_t frame = 0;
	Rank rank = Rank::NORMAL;
	Route route = Route::NONE;
	uint8_t padding[2] = {};
};
static_assert(sizeof(Progress) == 64);

// What follows once the boss of a scene is defeated.
enum class AfterScene : uint8_t { ROUTE_CHOICE, NEXT_SCENE, ENDING };
AfterScene after_scene(const Progress &progress);
// 0 for the Shrine, then odd numbers for Makai and even ones for Jigoku.
int scene_of(const Progress &progress);

enum class Phase : uint8_t {
	ENTERING, // cards are dealt, or the boss appears
	WAITING, // Reimu can move, and her first shot starts the scene
	PLAYING,
	HARRY_UP, // everything stops for the warning
	HIT, // everything stops. A bomb at its beginning saves her
	RESPAWNING,
	DEFEATED, // the boss disappears
	BONUS,
	GAME_OVER,
	FINISHED, // the scene is over
};

struct Player {
	static constexpr int W = 32;
	static constexpr int H = 32;
	static constexpr int LEFT_MAX = (PLAYFIELD_RIGHT - W);
	static constexpr int LEFT_START = (PLAYFIELD_CENTER_X - (W / 2));
	static constexpr int TOP = (PLAYFIELD_BOTTOM - H);

	enum class Mode : uint8_t { REGULAR, SHOOT, SWING, SLIDE, SPECIAL };
	enum class Special : uint8_t {
		MOVING_FLIP_KICK, STANDING_FLIP_KICK, SLIDE_KICK, SHOT_COMBO
	};
	// Which sprite sheet [cel] belongs to. The wider ones are centered on her.
	enum class Sheet : uint8_t { REGULAR_32X32, ACTION_48X48, SLIDE_48X32 };

	int left = LEFT_START;
	int left_before = LEFT_START;
	int invincible_frames = 0;
	bool invincible = false;
	bool invincible_to_orb = false;
	bool deflecting = false; // pushes pellets away
	bool sliding = false;

	Mode mode = Mode::REGULAR;
	Special special = Special::MOVING_FLIP_KICK;
	int specials = 0; // in the current combo
	int mode_frame = 0;
	int direction = 0; // of the shot or slide: -1 left, 0 none, +1 right
	int facing = -1;
	uint8_t dash_cycle = 0;
	bool combo_enabled = false;

	Sheet sheet = Sheet::REGULAR_32X32;
	uint8_t cel = 0;

	int center_x() const { return (left + (W / 2)); }
	static constexpr int CENTER_Y = (TOP + (H / 2));
};

struct Orb {
	static constexpr int W = 32;
	static constexpr int H = 32;
	static constexpr int LEFT_MAX = (PLAYFIELD_RIGHT - W);
	static constexpr int TOP_MIN = PLAYFIELD_TOP;
	static constexpr int TOP_MAX = (PLAYFIELD_BOTTOM - H);

	enum class Force : uint8_t { BOUNCE, BOUNCE_TOP, SHOT };

	int left = (LEFT_MAX - 8);
	int top = (TOP_MAX - 88);
	int left_before = left;
	int top_before = top;
	int velocity_x = -4; // 0, 4 or 8 in either direction
	float velocity_y = 0;
	float force = -8;
	int force_frame = 0; // how long it has been acting
	int rotation = 0;
	bool in_portal = false;

	int cel() const { return (rotation / 3); }
};

struct Shot {
	static constexpr int SIZE = 16;
	static constexpr int SPEED = 12;

	bool moving = false;
	uint8_t decay_frame = 0;
	int16_t left = 0, top = 0;
};

struct Bomb {
	static constexpr int FRAMES_SIGNS = 50; // then it does damage
	static constexpr int FRAMES = 140;

	bool requested = false;
	bool active = false;
	bool damaging = false;
	int frame = 0;
};

struct Card {
	enum class State : uint8_t { ALIVE, FLIPPING, REMOVED };
	static constexpr int FRAMES_PER_CEL = 6;
	static constexpr int FLIP_FRAMES = (5 * FRAMES_PER_CEL);
	static constexpr int SCORE_FIRST_FRAME = 15;
	static constexpr int SCORE_RISES_FRAME = 21;
	static constexpr int SCORE_LAST_FRAME = 27;

	State state;
	uint8_t flips; // that it needs after the current one
	uint8_t frame;
	int16_t left, top;
	uint16_t score; // to show, or 0
};

struct Obstacle {
	enum class Turret : uint8_t { READY, WARM_UP, FIRE, COOLDOWN };

	ObstacleType type;
	Turret turret;
	uint8_t cooldown;
	int16_t frame; // turret: until it fires, others: since the orb touched it
	int16_t left, top;

	bool is_turret() const {
		return (
			(type >= ObstacleType::TURRET_SLOW) &&
			(int(type) < (int(ObstacleType::TURRET_QUICK) + TURRET_GROUPS))
		);
	}
};

struct Portals {
	int entered = -1; // obstacle. Blocks the others until it can be used again
	int exit = -1;
};

struct Item {
	enum class State : uint8_t { FREE, SPLASH, FALL, BOUNCE, COLLECTED };
	enum class Type : uint8_t { POINT, BOMB };
	static constexpr int SIZE = 32;

	State state;
	Type type;
	uint8_t radius; // of the splash
	uint8_t frames; // left to show the text
	int16_t left, top;
	int16_t velocity_y;
	int32_t points; // to show, 0: got a bomb
};

enum class PelletMotion : uint8_t {
	REGULAR, GRAVITY, SLING_AIMED, FALL_FROM_TOP, SPIN, CHASE
};

enum class PelletGroup : uint8_t {
	DOWN_1, AIMED_1,
	WIDE_2, NARROW_2, WIDE_3, NARROW_3, WIDE_4, NARROW_4, WIDE_5, NARROW_5,
	AIMED_WIDE_2, AIMED_NARROW_2, AIMED_WIDE_3, AIMED_NARROW_3,
	AIMED_WIDE_4, AIMED_NARROW_4, AIMED_WIDE_5, AIMED_NARROW_5,
	RANDOM_AIMED_1, RANDOM_WIDE_1,
};

// Positions, velocities and speeds are in subpixels.
struct Pellet {
	static constexpr int SIZE = 8;
	static constexpr int DECAY_FRAMES = 21;

	enum class State : uint8_t { FREE, CLOUD, MOVING };

	State state;
	PelletMotion motion;
	uint8_t decay_frame;
	uint8_t cloud_frame;
	int8_t sling; // +1 clockwise, -1 the other way, 0 not chosen yet
	int16_t angle; // of a sling or spin
	int16_t speed; // of the motion
	int32_t left, top;
	int16_t vx, vy;
	int32_t spin_x, spin_y;
	int16_t spin_vx, spin_vy;
};

// Missiles explode on reaching the edges of the playfield.
struct Missile {
	static constexpr int SIZE = 16;

	enum class State : uint8_t { FREE, MOVING, HIT };

	State state;
	uint8_t hit_frame;
	int32_t left, top;
	int32_t left_before, top_before;
	int32_t vx, vy;
};

// Coordinates and step vectors are Q24.8 fixed point.
struct Laser {
	bool alive;
	bool damaging;
	uint8_t width;
	uint8_t color;
	int32_t origin_x, origin_y;
	int32_t start_x, start_y;
	int32_t end_x, end_y;
	int32_t step_x, step_y;
	int length;
	int extend_speed;
	int moveout_speed;
	int age;
	int moveout_at_age;
};

enum class ParticleOrigin : uint8_t {
	NONE, TOP, TOP_RIGHT, RIGHT, BOTTOM_RIGHT, BOTTOM, BOTTOM_LEFT, LEFT, TOP_LEFT
};

struct Particle {
	bool alive;
	int32_t x, y;
	int32_t vx, vy;
};

// State shared by every boss. Boss-specific fields live in their own structs.
struct Boss {
	int hp = 0;
	int max_hp = 0;
	int hit_frame = 0;
	bool invincible = false;
	int left = 0;
	int top = 0;
	int left_before = 0;
	int top_before = 0;
	int width = 0;
	int height = 0;
	bool defeated = false;
	bool slam_landed = false; // edge-triggered by StageArt for landing effects
	int entrance_frames = 200;
	int defeat_frames = 120;

	int center_x() const { return (left + (width / 2)); }
	int center_y() const { return (top + (height / 2)); }
};

struct SinGyoku {
	static constexpr int SIZE = 96;
	static constexpr int LEFT_START = (PLAYFIELD_CENTER_X - (SIZE / 2));
	static constexpr int TOP_START = 96;
	static constexpr int HP = 8;
	static constexpr int HP_PHASE_2 = 6;
	static constexpr int INVINCIBLE_FRAMES = 40;

	enum class Pattern : uint8_t {
		SPRAY, SLAM, CHASING, DOWNWARDS, CROSSING, SLINGS
	};
	enum class Form : uint8_t { SPHERE, FLASH, PERSON };

	int phase = 1;
	Pattern pattern = Pattern::SPRAY;
	int frame = 0;
	Form form = Form::SPHERE;
	int cel = 0; // of the form

	int direction = 1; // of the spray
	uint8_t angle = 0;
	Vector velocity = {};
	bool rising = false;
};

struct Mima {
	static constexpr int W = 128;
	static constexpr int H = 160;
	static constexpr int ANIM_TOP = 48;
	static constexpr int ANIM_H = 64;
	static constexpr int BASE_CENTER_X = PLAYFIELD_CENTER_X;
	static constexpr int BASE_CENTER_Y = (PLAYFIELD_TOP + ((PLAYFIELD_H / 42) * 17));
	static constexpr int BASE_LEFT = (BASE_CENTER_X - (W / 2));
	static constexpr int BASE_TOP = (BASE_CENTER_Y - (H / 2));
	static constexpr int HP = 12;
	static constexpr int HP_PHASE_1_END = 6;
	static constexpr int ENTRANCE_FRAMES = 102;
	static constexpr int PILLARS = 8;

	int phase = 1;
	int pattern = 0;
	int frame = 0;
	bool pending_phase_2 = false;
	bool visible = false;
	bool orb_hitbox_active = true;
	bool meteor_active = true;
	bool casting = false;
	int spreadin_interval = 4;
	int spreadin_speed = 8;
	int reveal_h = 0; // half height revealed during spread-in, 0..H/2
	int hop = -1;
	int hop_dir = 0; // 0: right, 1: left
	int darken = 0; // 0..3 during hop pattern
	int square_count = 0; // 0, 1 or 2 rotating squares shown
	int square_radius = 0;
	uint8_t square_angle = 0;
	int square_corners_x[4] = {};
	int square_corners_y[4] = {};
	int target_left = 0;
	uint8_t attack_angle = 0;
	int attack_speed = 0;
	int pillar_time[PILLARS] = {};
	int pillar_x[PILLARS] = {};
};

struct Elis {
	static constexpr int HP = 14;
	static constexpr int HIT_POINTS = 7000;
	static constexpr int ENTRANCE_FRAMES = 140;
	static constexpr int DEFEAT_FRAMES = 120;
	static constexpr int GIRL_W = 128;
	static constexpr int GIRL_H = 96;
	static constexpr int BAT_W = 48;
	static constexpr int BAT_H = 32;
	static constexpr int BASE_CENTER_X = PLAYFIELD_CENTER_X;
	static constexpr int BASE_CENTER_Y = (PLAYFIELD_TOP + ((PLAYFIELD_H / 21) * 5));
	static constexpr int BASE_LEFT = (BASE_CENTER_X - (GIRL_W / 2));
	static constexpr int BASE_TOP = (BASE_CENTER_Y - (GIRL_H / 2));
	static constexpr int BIG_CIRCLE_R = 128;
	static constexpr int RIFTS_MAX = 5;
	static constexpr int SPHERES_MAX = 10;

	enum Form : uint8_t { GIRL = 0, BAT = 1 };
	enum SheetKind : uint8_t { SHEET_STILL = 0, SHEET_ATTACK = 1, SHEET_BAT = 2 };

	struct Point {
		bool active = false;
		int left = 0;
		int top = 0;
		uint8_t cel = 0;
	};

	int phase = 1; // 1..5 (0 handled in ENTRANCE)
	int frame = 0;
	Form form = GIRL;
	SheetKind sheet = SHEET_STILL;
	uint8_t cel = 0;
	bool visible = true;
	bool hitbox_active = true;
	int pattern = 1;
	int subpattern = 0;
	int bat_pattern = 0;
	bool teleport_done = false;
	bool transforming = false;
	int star_frame = 0;
	uint8_t star_angle = 0;
	bool star_active = false;
	bool circle_active = false;
	int circle_cx = 0;
	int circle_cy = 0;
	int circle_r = BIG_CIRCLE_R;
	bool safety_active = false;
	int safety_target_left = 0;
	int safety_frame = 0;
	bool laser_dir_right = false;
	int laser_speed = 50;
	int param = 0;
	int bat_vx = 0;
	int bat_vy = 0;
	int bat_target_left = 0;
	int bat_target_top = 0;
	int bat_frames_left = 0;
	int girl_left = BASE_LEFT;
	int girl_top = BASE_TOP;
	int bat_left = (BASE_LEFT + ((GIRL_W - BAT_W) / 2));
	int bat_top = (BASE_TOP + ((GIRL_H - BAT_H) / 2));
	Point rifts[RIFTS_MAX] = {};
	Point spheres[SPHERES_MAX] = {};
	Point stars[5] = {};

	int girl_center_x() const { return (girl_left + (GIRL_W / 2)); }
	int girl_center_y() const { return (girl_top + (GIRL_H / 2)); }
	int bat_center_x() const { return (bat_left + (BAT_W / 2)); }
	int bat_center_y() const { return (bat_top + (BAT_H / 2)); }
	int girl_lefteye_x() const { return (girl_left + 60); }
	int girl_lefteye_y() const { return (girl_top + 28); }
};

struct Kikuri {
	static constexpr int DISC_X = 320;
	static constexpr int DISC_Y = 180;
	static constexpr int DISC_RADIUS = 90;
	static constexpr int EYE_LEFT_X = 307;
	static constexpr int EYE_RIGHT_X = 336;
	static constexpr int EYE_Y = 147;
	static constexpr int LIGHTBALL_X = 320;
	static constexpr int LIGHTBALL_Y = 224;
	static constexpr int HP = 14;
	static constexpr int HP_PHASE_2_END = 10;
	static constexpr int HP_PHASE_5_END = 6;
	static constexpr int ENTRANCE_FRAMES = 140;
	static constexpr int SOULS = 2;
	static constexpr int TEARS = 10;
	static constexpr int SOUL_W = 32;
	static constexpr int SOUL_H = 32;
	static constexpr int TEAR_W = 16;
	static constexpr int TEAR_H = 16;
	static constexpr int TEAR_TOP_MAX = (PLAYFIELD_BOTTOM - TEAR_H);

	struct Soul {
		bool active = false;
		int left = 0;
		int top = 0;
		int left_before = 0;
		int top_before = 0;
		uint8_t cel = 0;
		uint8_t lock = 0;

		int center_x() const { return (left + (SOUL_W / 2)); }
		int center_y() const { return (top + (SOUL_H / 2)); }
	};

	struct Tear {
		uint8_t frame = 0; // 0 = free; >0 when falling/rippling
		int left = 0;
		int top = 0;
		int left_before = 0;
		int top_before = 0;
		uint8_t lock = 0;
	};

	int phase = 2;
	int frame = 0;
	int subphase_4 = 0; // 0=activation, 1=spreads, 2=done
	int phase_6_pattern = 0;
	int patterns_done = 0;
	int lightball_warmth = 0; // 0..5 during phase 3
	uint8_t spiral_angle = 0;
	uint8_t spiral_drift = 0;
	int spiral_interval = 4;
	int spiral_dist = DISC_RADIUS;
	int pattern_param = 0; // shared across phase 6 patterns (original quirk)
	int laser_half_range = 0;
	Soul souls[SOULS] = {};
	Tear tears[TEARS] = {};
};

struct YuugenMagan {
	static constexpr int HP = 16;
	static constexpr int HIT_POINTS = 5000;
	static constexpr int ENTRANCE_FRAMES = 100;
	static constexpr int DEFEAT_FRAMES = 120;
	static constexpr int EYES = 5;
	static constexpr int EYE_W = 64;
	static constexpr int EYE_H = 48;
	static constexpr int LINES_MAX = 12;

	// Eye indices match EF_* bit order.
	enum EyeId : int { WEST = 0, EAST = 1, SOUTHWEST = 2, SOUTHEAST = 3, NORTH = 4 };
	enum EyeCel : uint8_t {
		HIDDEN = 0, CLOSED = 1, HALFOPEN = 2, DOWN = 3, LEFT = 4, RIGHT = 5, AHEAD = 6
	};
	enum PentagramPhase : uint8_t {
		P_PREPARE_1 = 0, P_SPIN_CW_1 = 1, P_SPIN_CCW_1 = 2, P_SPIN_CW_2 = 3,
		P_SPIN_CCW_2 = 4, P_SPIN_CW_3 = 5, P_SLAM_1 = 6,
		P_PREPARE_2 = 7, P_GROW = 8, P_SLAM_2 = 9,
	};

	struct Eye {
		int left = 0;
		int top = 0;
		uint8_t cel = HIDDEN;
		bool hitbox_active = false;

		int center_x() const { return (left + (EYE_W / 2)); }
		int center_y() const { return (top + (EYE_H / 2)); }
		int offcenter_x() const { return (center_x() - 4); }
		int iris_top() const { return (center_y() + 4); }
		int iris_center_y() const { return (iris_top() + 4); }
		int pupil_bottom() const { return (center_y() + 12); }
	};

	struct Line {
		bool active = false;
		bool vertical = false; // downward eye laser
		int x1 = 0;
		int y1 = 0;
		int x2 = 0;
		int y2 = 0;
	};

	int phase = 0;
	int frame = 0;
	int subphase = 0;
	int param = 0;
	int interval = 300;
	int iterations = 0;
	int after_hit_frame = 0;
	uint8_t open_mask = 0;
	uint8_t angle_sw = 0;
	uint8_t angle_se = 0;
	uint8_t pellet_angle = 0;
	int target_left = 0;
	int missile_count = 0;
	int x_edge_offset = 0;
	int shrink_dist = 0;
	int sub_frame = 0;
	// Red, green and blue of the big sign in the background. 0 to 15 can be seen.
	// Quirk: brightening goes past 15 and overflows, like in the original.
	int8_t sign_color[3] = { 5, 5, 5 };
	bool sign_reddens = false; // while all eyes open for the pentagram
	int pent_phase = P_PREPARE_1;
	int pent_angle = 0;
	int pent_radius = 64;
	int pent_cx = 320;
	int pent_cy = 224;
	int pent_vx = 0;
	int pent_vy = 0;
	int pent_x[5] = {};
	int pent_y[5] = {};
	int line_count = 0;
	Line lines[LINES_MAX] = {};
	Eye eyes[EYES] = {};
};

struct Konngara {
	static constexpr int HP = 18;
	static constexpr int HIT_POINTS = 10000;
	static constexpr int ENTRANCE_FRAMES = 140;
	static constexpr int DEFEAT_FRAMES = 180;
	static constexpr int SNAKES_MAX = 4;
	static constexpr int SNAKE_TRAIL = 5;
	static constexpr int CHOOSE_NEW = 99;
	static constexpr int HEAD_LEFT = 280;
	static constexpr int HEAD_TOP = 80;
	static constexpr int FACE_LEFT = 280;
	static constexpr int FACE_TOP = 128;
	static constexpr int CUP_LEFT = 296;
	static constexpr int CUP_TOP = 188;
	static constexpr int CUP_CENTER_X = 312;
	static constexpr int SLEEVE_LEFT = 290;
	static constexpr int SLEEVE_TOP = 200;
	static constexpr int EYE_X = 316;
	static constexpr int EYE_Y = 140;
	static constexpr int SWORD_X = 410;
	static constexpr int SWORD_Y = 70;

	enum class FaceDir : uint8_t { RIGHT = 0, LEFT = 1, CENTER = 2 };
	enum class FaceExpr : uint8_t { NEUTRAL = 0, CLOSED = 1, GLARE = 2, AIM = 3 };

	struct Snake {
		bool active = false;
		int left[SNAKE_TRAIL] = {};
		int top[SNAKE_TRAIL] = {};
		int vx = 0;
		int vy = 0;
		bool locked = false;
		int target_left = 0;
	};

	int phase = 1;
	int frame = 0;
	int pattern = CHOOSE_NEW;
	int pattern_prev = CHOOSE_NEW;
	int patterns_done = 0;
	FaceDir face_dir = FaceDir::CENTER;
	FaceExpr face_expr = FaceExpr::NEUTRAL;
	bool face_can_change = true;
	int bg_picture = -1; // -1 default, 0..6 slash, 7..15 Kuji defeat
	int siddham_flash = 0; // 0..16
	bool diamond_active = false;
	int diamond_count = 0; // 0, 1 or 4
	int diamond_x[4] = {};
	int diamond_y[4] = {};
	int diamond_vx[2] = {};
	int diamond_vy[2] = {};
	int diamond_dir = 0;
	int diamond_edges_frame = 0;
	int diamond_pellet_speed = 48;
	bool swordray_active = false;
	int swordray_x = 0;
	int swordray_y = 0;
	int spawner_x = 0;
	int spawner_y = 0;
	uint8_t spray_offset = 0;
	int spray_delta = -8;
	int spray_count = 0;
	uint8_t cup_angle = 0x40;
	int pattern_param = 0;
	bool laser_right_to_left = false;
	Snake snakes[SNAKES_MAX] = {};
};

struct Sariel {
	static constexpr int HP_FORM1 = 18;
	static constexpr int HP_FORM2 = 6;
	static constexpr int HIT_POINTS = 10000;
	static constexpr int ENTRANCE_FRAMES = 140;
	static constexpr int FORM1_SHAKE_FRAMES = 200;
	static constexpr int FORM1_DEFEAT_FRAMES = (FORM1_SHAKE_FRAMES + 40);
	static constexpr int DEFEAT_FRAMES = 180;

	static constexpr int SHIELD_LEFT = 304;
	static constexpr int SHIELD_TOP = 144;
	static constexpr int SHIELD_W = 48;
	static constexpr int SHIELD_H = 48;
	static constexpr int SHIELD_CENTER_X = 320;
	static constexpr int SHIELD_CENTER_Y = 164;
	static constexpr int DRESS_LEFT = 280;
	static constexpr int DRESS_TOP = 192;
	static constexpr int WAND_LEFT = 296;
	static constexpr int WAND_TOP = 48;
	static constexpr int WAND_EMIT_LEFT = 340;
	static constexpr int WAND_EMIT_TOP = 64;
	static constexpr int FACE_LEFT = 314;
	static constexpr int FACE_TOP = 104;
	static constexpr int FACE_W = 64;
	static constexpr int FACE_H = 64;
	static constexpr int FACE_CENTER_Y = (FACE_TOP + (FACE_H / 4));
	static constexpr int SEAL_CENTER_X = 320;
	static constexpr int SEAL_CENTER_Y = 185;
	static constexpr int SEAL_RADIUS = 140;
	static constexpr int A2_ORBS_L_CENTER_X = 64;
	static constexpr int A2_ORBS_R_CENTER_X = 568;
	static constexpr int A2_ORBS_CENTER_Y = 160;

	static constexpr int BIRDS_MAX = 30;
	static constexpr int VORTICES_MAX = 2;
	static constexpr int LEAVES_MAX = 30;
	static constexpr int SPARKS_MAX = 30;
	static constexpr int LASER_SPAWNERS = 10;

	static constexpr int PHASE_FORM1_DEFEATED = 99;
	static constexpr int PHASE_FORM2 = 100;

	struct Bird {
		bool active = false;
		float left = 0;
		float top = 0;
		float vx = 0;
		float vy = 0;
		int hatch_time = 0;
		int hatch_frames = 25;
	};

	struct Egg {
		int left = 0;
		int top = 0;
	};

	struct Vortex {
		bool active = false;
		int left = 0;
		int top = 0;
	};

	struct Spark {
		bool active = false;
		float x = 0;
		float y = 0;
		float vx = 0;
		float vy = 0;
		int age = 0;
	};

	struct Leaf {
		uint8_t state = 0; // 0 free, 1 spark, 2..4 splash, 5 falling leaf
		int32_t x = 0; // decimal subpixels (x10)
		int32_t y = 0;
		int32_t vx = 0;
		int32_t vy = 0;
		int splash_timer = 0;
	};

	int phase = 1;
	int frame = 0;
	int pattern = 0;
	int patterns_done = 0;
	int patterns_until_next = 1;
	int bg_picture = 0; // 0..3 = A1..A4, 4 = A5, 5 = A6
	int bg_trans_progress = 0; // 0..100 during bg transition
	bool form2_song = false;

	int shield_cel = 0;
	int dress_cel = 0;
	int wand_cel = -1; // -1 lowered, 0 raising, 1 raised
	int wand_frame = 0;
	bool wand_raise_done = false;
	int flash_frames = 0; // soft flash during transitions/shake
	int shake_frames = 0;
	int pulse_level = 0; // 0..10
	int pulse_dir = 0;

	// Pattern shared parameter (matches union pattern_state).
	int param = 0;
	int a2_interval = 12;

	// Laser spawner rings (purple lasers).
	bool spawner_active[LASER_SPAWNERS] = {};
	int spawner_x[LASER_SPAWNERS] = {};
	int spawner_y[LASER_SPAWNERS] = {};
	int spawner_r[LASER_SPAWNERS] = {};

	// Vortices.
	Vortex vortices[VORTICES_MAX] = {};
	int vortex_dir1 = 0;
	int vortex_dir2 = 0;

	// Birds and ellipse egg spawner.
	Bird birds[BIRDS_MAX] = {};
	Egg eggs[BIRDS_MAX] = {};
	int egg_count = 0;
	int bird_group = 0;
	bool cross_active = false;
	int cross_x = 0; // subpixels (x16)
	int cross_y = 0;
	int cross_vx = 0;
	int cross_vy = 0;
	int cross_cel = 0;

	// Detonating snowflake.
	int flake_phase = -1; // -1 reset, 0 raising, 1 spawn, 2 moving, 3 det start, >=5 det active
	int flake_x = 0; // subpixels (x16)
	int flake_y = 0;
	int flake_vx = 0;
	int flake_vy = 0;
	int flake_r1 = 0;
	int flake_r2 = 0;
	int flake_ri = 0;
	int flake_star_x = 0;
	int flake_star_y = 0;

	// A2 rings, radial stacks, dotted circle.
	uint8_t angle = 0;
	uint8_t angle_vel = 0;
	bool dotted_active = false;
	int dotted_r = 0;

	// Spawn rays and debris.
	bool ray_active = false;
	bool ray_sym = false;
	int ray_ox = 0;
	int ray_oy = 0;
	int ray_tx = 0;
	int ray_ty = 0;
	int ray_vx = 0;
	int ray_vy = 0;
	int ray_target_first = 0;
	int ray_debris_cel = 3;
	bool debris_active = false;

	// Form 2 curved sprays.
	int spray_sub = 0;
	int spray_target_x = 0;
	float spray_speed = 7.0f;

	Spark sparks[SPARKS_MAX] = {};
	Leaf leaves[LEAVES_MAX] = {};
};

struct Bonus {
	int time = 0;
	int combo = 0;
	int resources = 0; // lives and bombs
	int stage = 0;
	int total = 0;
	bool released = false; // no key that was held before may close it
	int frame = 0;
};

class World {
public:
	static constexpr int PELLETS = 100;
	static constexpr int MISSILES = 50;
	static constexpr int LASERS = 10;
	static constexpr int PARTICLES = 40;
	static constexpr int HARRY_UP_FRAMES = 54;
	static constexpr int LATE_BOMB_FRAMES = 8;
	static constexpr int HIT_FRAMES = 32;
	static constexpr int RESPAWN_FRAMES = 30;
	static constexpr int BOSS_ENTRANCE_FRAMES = 200;
	static constexpr int DEFEAT_FRAMES = 120;

	World(const SceneData &scene, const Progress &progress, uint32_t seed);

	void step(uint8_t keys);

	// After GAME_OVER: plays the same stage again with new lives.
	void continue_game();

	int stage_in_scene() const { return (progress.stage % STAGES_PER_SCENE); }
	bool is_boss_stage() const {
		return (stage_in_scene() == (STAGES_PER_SCENE - 1));
	}
	bool is_final_boss() const { return (progress.stage == 19); }
	int scene_id() const;
	int stage_timer_start() const;

	const SceneData &scene;
	Random random;
	Progress progress;

	Phase phase = Phase::ENTERING;
	int phase_frame = 0;
	uint32_t sounds = 0; // to be started in this frame, one bit for each

	Player player;
	Orb orb;
	Shot shots[8] = {};
	Bomb bomb;
	Card cards[TILES] = {};
	int card_count = 0;
	Obstacle obstacles[TILES] = {};
	int obstacle_count = 0;
	Portals portals;
	bool side_bars_blocked = false;
	Item items[14] = {};
	Pellet pellets[PELLETS] = {};
	Missile missiles[MISSILES] = {};
	Laser lasers[LASERS] = {};
	Particle particles[PARTICLES] = {};
	uint8_t particle_cycle = 0;
	Boss boss;
	SinGyoku singyoku;
	YuugenMagan yuugenmagan;
	Mima mima;
	Elis elis;
	Kikuri kikuri;
	Konngara konngara;
	Sariel sariel;
	Bonus bonus;

	int flip_cycle = 0; // decides which cards drop an item
	bool first_stage = true; // since the scene began, or was continued
	int combo = 0; // cards since the orb was on the ground
	int combo_max = 0;
	int timer = 0;
	int ticks_since_harry_up = 0;
	uint8_t harry_up_cycle = 0;
	bool hit = false;
	bool last_life = false; // while HIT: the game is over afterwards

	void play_sound(Sound sound) { sounds |= (1u << sound); }

	// stage.cpp
	void stage_start();
	void scene_start();
	void life_reset();
	// Until all cards are there. One more starts to turn in every frame.
	int dealing_frames() const;
	void play_frame(uint8_t keys);
	void hit_update();
	void respawn_update();
	void timer_tick();
	void bonus_start();
	void bonus_update(uint8_t keys);
	void extend_check();
	void pellet_speed_raise(int delta);
	void pellet_speed_lower(int max, int delta);

	// player.cpp
	void keys_update(uint8_t keys);
	void player_reset();
	void player_update();
	void player_regular();
	void player_shoot();
	void player_swing();
	void player_slide();
	void player_special();
	void player_special_start(Player::Special special);
	Player::Special player_special_for_direction() const;
	bool player_combo();
	void player_stop();
	void player_move(int distance);
	void player_show(Player::Sheet sheet, int cel);
	void player_stand(int cel);

	// orb.cpp
	void orb_new_force(Orb::Force type);
	void orb_new_force(float force);
	void orb_move_x();
	void orb_move_y();
	void orb_update();
	void orb_reflect_y() { orb_new_force(-orb.velocity_y); }
	void orb_hit_player();
	void orb_repel(int swing);
	void orb_push(int velocity_x);
	bool orb_near_player(int w, int h) const;

	// shots.cpp
	void shots_add(int left);
	void shots_update();
	void shots_clear();
	bool shots_hit_pellet(int left, int top);
	void shots_hit_boss(int left, int top, int right, int bottom);

	// bomb.cpp
	void bomb_start();
	void bomb_update();
	bool bomb_hurts_boss() const;

	// cards.cpp
	void cards_init();
	void cards_hit();
	void cards_flip(int i);
	bool cards_update(); // returns true when none is left

	// obstacles.cpp
	void obstacles_init();
	void obstacles_reset();
	void obstacles_update();
	void bumper_update(Obstacle &bumper);
	void bar_update(Obstacle &bar);
	void turret_update(Obstacle &turret);
	void portal_update(int i);
	bool orb_touches_tile(int left, int top) const;

	// items.cpp
	void items_add(Item::Type type, int left, int top);
	void items_update();
	void item_collect(Item &item);
	void items_clear();

	// pellets.cpp
	void pellets_add_group(int left, int top, PelletGroup group, int speed);
	void pellets_add(
		int left, int top, uint8_t angle, int speed,
		PelletMotion motion = PelletMotion::REGULAR, int motion_speed = 0,
		int spin_x = 0, int spin_y = 0
	);
	Pellet *pellet_new(int left, int top);
	int pellet_final_speed(int speed) const;
	bool pellets_with_cloud = false;
	void pellets_update();
	void pellet_apply_motion(Pellet &pellet);
	void pellet_touch(Pellet &pellet);
	bool pellet_hits_player(const Pellet &pellet) const;
	void pellets_decay();
	void pellets_clear();

	// boss.cpp
	void boss_start();
	void boss_enter_step();
	void boss_update();
	void boss_defeat_step();
	bool boss_hit_check(
		bool orb_touched, int shot_left, int shot_top, int shot_w, int shot_h,
		int hit_points, int invincible_frames = 40
	);
	bool boss_orb_hits(
		int entity_left, int entity_top, int hb_left, int hb_top,
		int hb_right, int hb_bottom
	) const;

	// missiles.cpp
	void missiles_add(int left, int top, int vx, int vy);
	void missiles_update();
	void missiles_clear();

	// lasers.cpp
	void lasers_spawn(
		int slot, int ox, int oy, int tx, int ty, int speed_x8,
		uint8_t color, int moveout_at_age, int width
	);
	void lasers_update();
	void lasers_clear();

	// particles.cpp
	void particles_clear();
	void particles_update(ParticleOrigin origin);

	// mima.cpp
	void mima_start();
	void mima_enter_step();
	void mima_update();
	void mima_spreadin(int final_left, int final_top);
	void mima_check_hits();
	void mima_pattern_square_pellets();
	void mima_pattern_aimed_missiles();
	void mima_pattern_two_squares();
	void mima_pattern_hop();
	void mima_pattern_pillars();
	void mima_pattern_halfcircle_missiles();
	void mima_pattern_spray();
	void mima_pattern_lasers();

	// elis.cpp
	void elis_start();
	void elis_enter_step();
	void elis_update();
	void elis_check_hits();
	bool elis_wave_teleport(int tx, int ty);
	void elis_rifts_update(int start_f, int end_f, bool bat_rel);
	void elis_rifts_clear();
	void elis_spheres_clear();
	bool elis_star_of_david();
	int elis_phase1(int id);
	int elis_phase3(int id);
	void elis_phase5();
	bool elis_safety_circle();

	// kikuri.cpp
	void kikuri_start();
	void kikuri_enter_step();
	void kikuri_update();
	void kikuri_check_hits();
	void kikuri_soul_move(int i, int dx, int dy);
	void kikuri_tears_add(int left, int top);
	void kikuri_tears_update();
	void kikuri_souls_diagonal(int bx, int by);
	void kikuri_pattern_spiral();
	void kikuri_pattern_spin_rings();
	void kikuri_phase4_souls();
	void kikuri_pattern_souls_spreads();
	void kikuri_pattern_drop_tears();
	void kikuri_pattern_crossed_lasers();
	void kikuri_pattern_souls_aimed();
	void kikuri_pattern_4_spiral();
	void kikuri_pattern_left_eye_lasers();
	void kikuri_pattern_rain_lines();
	void kikuri_pattern_vertical_lasers();

	// yuugenmagan.cpp
	void yuugenmagan_start();
	void yuugenmagan_enter_step();
	void yuugenmagan_update();
	void yuugenmagan_check_hits();
	void yuugenmagan_line_add(int x1, int y1, int x2, int y2, bool vertical = false);
	void yuugenmagan_lines_clear();
	void yuugenmagan_toggle_eyes(uint8_t close_mask, uint8_t open_mask, int counter);
	void yuugenmagan_recolor_sign(int darker, int brighter, int counter);
	void yuugenmagan_track_eyes(uint8_t mask);
	void yuugenmagan_pentagram_corners(int angle_offset);
	void yuugenmagan_pentagram_draw();
	void yuugenmagan_pentagram_aim();

	// konngara.cpp
	void konngara_start();
	void konngara_enter_step();
	void konngara_update();
	void konngara_defeat_step();
	void konngara_check_hits();
	void konngara_choose_pattern(int frame_min, int count_first, int count_second);
	void konngara_slash_animate();
	void konngara_snakes_spawn(int slot, int ox, int oy);
	void konngara_snakes_update(int count);
	void konngara_snakes_clear();
	void konngara_pattern_diamond_cross();
	void konngara_pattern_cup_symmetrical();
	void konngara_pattern_two_snakes();
	void konngara_pattern_aimed_rows();
	void konngara_pattern_cup_spray();
	void konngara_pattern_four_snakes();
	void konngara_pattern_rain_edges();
	void konngara_pattern_slash_rain();
	void konngara_pattern_lasers_spread();
	void konngara_pattern_slash_triangular();
	void konngara_pattern_sleeve_rain();
	void konngara_pattern_slash_aimed();

	// sariel.cpp
	void sariel_start();
	void sariel_enter_step();
	void sariel_update();
	void sariel_defeat_step();
	void sariel_check_hits();
	bool sariel_wand_raise();
	void sariel_wand_lower();
	void sariel_birds_clear();
	void sariel_birds_spawn(float left, float top, float vx, float vy);
	void sariel_birds_fire(int group);
	void sariel_birds_update();
	void sariel_sparks_clear();
	void sariel_sparks_vertical(bool from_bottom);
	void sariel_sparks_wavy();
	void sariel_sparks_horizontal();
	void sariel_leaves_clear();
	void sariel_leaves_update(int interval);
	void sariel_pattern_purple_lasers();
	void sariel_pattern_vortices();
	void sariel_pattern_ellipse_birds();
	void sariel_pattern_snowflake();
	void sariel_pattern_a2_rings();
	void sariel_pattern_sling_clusters();
	void sariel_pattern_four_lasers();
	void sariel_pattern_shake();
	void sariel_pattern_rain_top();
	void sariel_pattern_radial_stacks();
	void sariel_pattern_bottom_birds();
	void sariel_pattern_semicircles();
	void sariel_pattern_vertical_stacks();
	void sariel_pattern_curved_spray_once();
	void sariel_pattern_curved_spray_twice();
	void sariel_pattern_seal_rain();

	// singyoku.cpp
	void singyoku_start();
	void singyoku_update();
	void singyoku_check_hits();
	void singyoku_next_pattern();
	void singyoku_spin_up(int delta);
	void singyoku_rotate(int delta);
	void singyoku_move(int x, int y);
	void singyoku_spray();
	void singyoku_slam();
	void singyoku_transform(bool man);
	void singyoku_fire_chasing();
	void singyoku_fire_downwards();
	void singyoku_fire_crossing();
	void singyoku_fire_slings();

private:
	// Keys that were pressed and not used yet. Releasing one takes it back,
	// apart from the bomb.
	uint8_t held = 0;
	uint8_t held_before = 0;
	bool shot_pressed = false;
	bool strike_pressed = false;
};
