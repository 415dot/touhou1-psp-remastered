#pragma once

#include <cstdint>

#include "maths.hpp"
#include "playfield.hpp"
#include "stage_data.hpp"

// The rules of Touhou 1. Nothing in here knows about the PSP or draws anything.
// [step] plays one frame, and everything the screen shows can be read afterwards.
// A name that ends in "_before" is the same thing one frame earlier.

enum class Rank : uint8_t { EASY, NORMAL, HARD, LUNATIC };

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
	SOUND_MISS = 5, // also when a boss is defeated
	SOUND_BOMB_SIGNS = 8, // also when SinGyoku starts to spin
	SOUND_BOMB = 9,
	SOUND_SLIDE = 11, // also for every combo move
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

	int32_t stage = 0; // within all 20
	int32_t score = 0;
	int32_t extends = 0; // how many the score has earned
	int32_t lives = LIVES_START; // counts the current one as 0
	int32_t bombs = BOMBS_START;
	int32_t continue_bombs = BOMBS_START; // she gets this many after a continue
	int32_t pellet_speed = 0; // added to every new pellet, in 40ths of its speed
	int32_t point_value = 0; // of the last point item
	int32_t continues = 0;
	uint32_t frame = 0;
	Rank rank = Rank::NORMAL;
};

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

	int left = LEFT_START;
	int top = TOP_START;
	int left_before = LEFT_START;
	int top_before = TOP_START;
	int hp = HP;
	int phase = 1;
	Pattern pattern = Pattern::SPRAY;
	int frame = 0;
	int hit_frame = 0;
	bool invincible = false;
	Form form = Form::SPHERE;
	int cel = 0; // of the form

	int direction = 1; // of the spray
	uint8_t angle = 0;
	Vector velocity = {};
	bool rising = false;

	int center_x() const { return (left + (SIZE / 2)); }
	int center_y() const { return (top + (SIZE / 2)); }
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
	SinGyoku boss;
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

	// singyoku.cpp
	void boss_update();
	void boss_check_hits();
	void boss_next_pattern();
	void boss_spin_up(int delta);
	void boss_rotate(int delta);
	void boss_move(int x, int y);
	void boss_spray();
	void boss_slam();
	void boss_transform(bool man);
	void boss_fire_chasing();
	void boss_fire_downwards();
	void boss_fire_crossing();
	void boss_fire_slings();

private:
	// Keys that were pressed and not used yet. Releasing one takes it back,
	// apart from the bomb.
	uint8_t held = 0;
	uint8_t held_before = 0;
	bool shot_pressed = false;
	bool strike_pressed = false;
};
