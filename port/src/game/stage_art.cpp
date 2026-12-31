#include "stage_art.hpp"

namespace {

using Sheet = SpriteSheet;

// Numbers in the sheet of the stage.
constexpr int SHOT_QUARTERS = 1;
constexpr int ORB = 3;
constexpr int CARD_LAST_FLIP = 17;
constexpr int CELS_PER_CARD = 3; // front, half and edge
constexpr int CARD_REMOVED = 21;
constexpr int BUMPER = 22;
constexpr int TURRET = 23;
constexpr int BAR_TOP = 25;
constexpr int PORTAL = 29;
constexpr int BOMB_ITEM = 32;
constexpr int POINT_ITEM = 33;

constexpr int PLAYER_MISS = 22;

constexpr int CARD_KINDS = 4;
constexpr int BOMB_SIGNS = 9;
constexpr int FADE_IN_FRAMES = 30;
constexpr int DEFEAT_BURST_FRAME = 84;

constexpr uint32_t WHITE = 0xFFFFFF;
constexpr uint32_t GOLD = 0xFFC860;
constexpr uint32_t CRIMSON = 0xD01838;
constexpr uint32_t BLUE = 0x7088FF;
constexpr uint32_t NIGHT = 0x060216;

int limit(int value, int max) {
	return ((value > max) ? max : value);
}

// A card that needs [flips] more flips after the current one.
int card_front(int flips) {
	return (CARD_LAST_FLIP - (CELS_PER_CARD * limit(flips, (CARD_KINDS - 1))));
}

float center_of(int tile) {
	return (tile + (TILE / 2.0f));
}

// From 0 to 1 and back, once in [frames].
float pulse(int frame, int frames) {
	const int half = (frames / 2);
	const int n = (frame % frames);
	return (float((n < half) ? n : (frames - n)) / half);
}

Sheet boss_sheet(SinGyoku::Form form) {
	switch (form) {
	case SinGyoku::Form::FLASH: return Sheet::BOSS_FLASH;
	case SinGyoku::Form::PERSON: return Sheet::BOSS_PERSON;
	default: return Sheet::BOSS_SPHERE;
	}
}

}

void StageArt::start(const World &world) {
	effects.clear();
	shake = 0;
	frame = 0;
	combo_card = -1;
	combo_frames = 0;
	remember(world);
	update(world);
}

void StageArt::remember(const World &world) {
	phase = world.phase;
	stage = world.progress.stage;
	boss_hp = world.boss.hp;
	boss_rising = world.boss.rising;
	bomb_active = world.bomb.active;
	for (int i = 0; i < world.card_count; i++) {
		cards[i] = world.cards[i].state;
	}
	for (int i = 0; i < 14; i++) {
		items[i] = world.items[i].state;
		item_tops[i] = world.items[i].top;
	}
	for (int i = 0; i < World::PELLETS; i++) {
		const Pellet &p = world.pellets[i];
		pellets[i] = { (p.state == Pellet::State::MOVING), p.left, p.top };
	}
}

void StageArt::add_events(const World &world) {
	const float player_x = world.player.center_x();
	const float orb_x = (world.orb.left + (Orb::W / 2));
	const float orb_y = (world.orb.top + (Orb::H / 2));
	if (stage != world.progress.stage) {
		effects.clear();
		combo_card = -1;
		combo_frames = 0;
		remember(world);
	}

	for (int i = 0; i < world.card_count; i++) {
		const Card &card = world.cards[i];
		if ((card.state == Card::State::FLIPPING) && (cards[i] != card.state)) {
			effects.item_taken(center_of(card.left), center_of(card.top), GOLD);
			combo_card = i;
			combo_frames = COMBO_FRAMES;
		} else if ((card.state == Card::State::REMOVED) && (cards[i] != card.state)) {
			effects.shot_hit(center_of(card.left), center_of(card.top));
		}
	}
	if (combo_frames > 0) {
		combo_frames--;
		// It goes back to 0 when the orb touches the ground.
		combo = ((world.combo > 0) ? world.combo : combo);
	}
	for (int i = 0; i < 14; i++) {
		const Item &item = world.items[i];
		if ((item.state == Item::State::COLLECTED) && (items[i] != item.state)) {
			effects.item_taken(
				center_of(item.left), center_of(item.top),
				((item.type == Item::Type::BOMB) ? CRIMSON : GOLD)
			);
		}
	}
	if (world.phase != phase) {
		if (world.phase == Phase::HIT) {
			effects.player_hit(player_x, Player::CENTER_Y);
			shake = 7;
		}
	}
	if (world.bomb.active != bomb_active) {
		if (world.bomb.active) {
			effects.bomb_starts(player_x, Player::CENTER_Y);
		} else {
			effects.bomb_ends(PLAYFIELD_CENTER_X, (PLAYFIELD_TOP + (PLAYFIELD_H / 2)));
		}
	}
	const bool shaken_by_bomb = (world.bomb.damaging && (world.phase == Phase::PLAYING));
	if (shaken_by_bomb && (shake < 4)) {
		shake = 4;
	}

	const float boss_x = world.boss.center_x();
	const float boss_y = world.boss.center_y();
	if (world.boss.hp < boss_hp) {
		effects.enemy_killed(((boss_x + orb_x) / 2), ((boss_y + orb_y) / 2));
		shake = 5;
	}
	if (world.boss.rising && !boss_rising) {
		effects.boss_burns(boss_x, PLAYFIELD_BOTTOM);
		shake = 8;
	}
	if (world.phase == Phase::DEFEATED) {
		if ((world.phase_frame < DEFEAT_BURST_FRAME) && ((world.phase_frame % 5) == 1)) {
			effects.boss_burns(boss_x, boss_y);
			shake = 3;
		} else if (world.phase_frame == DEFEAT_BURST_FRAME) {
			effects.boss_bursts(boss_x, boss_y);
			shake = 12;
		}
	}
	// She sparkles as long as nothing can hurt her.
	const bool safe = (world.player.invincible && (world.phase == Phase::PLAYING));
	if (safe && !world.bomb.active && ((frame % 5) == 0)) {
		const float around = (float((frame * 37) % 48) - 24);
		effects.bullet_vanishes(
			(player_x + around), (Player::CENTER_Y + (float((frame * 53) % 32) - 16))
		);
	}

	for (int i = 0; i < World::PELLETS; i++) {
		const Pellet &p = world.pellets[i];
		const bool moved = (pellets[i].shown && (p.state == Pellet::State::MOVING));
		pellets_moved[i][0] = (moved ? (p.left - pellets[i].left) : 0);
		pellets_moved[i][1] = (moved ? (p.top - pellets[i].top) : 0);
	}
}

// Modern change: cards turn smoothly. The original has three pictures for it, with
// black boxes around the card.
void StageArt::draw_cards(const World &world) {
	constexpr int FULL = DrawList::FULL_WIDTH;
	constexpr int DEALING_FRAMES = (3 * Card::FRAMES_PER_CEL);
	constexpr int REMOVED_ALPHA = 150;
	constexpr int HALF_FLIP = (Card::FLIP_FRAMES / 2);
	for (int i = 0; i < world.card_count; i++) {
		const Card &card = world.cards[i];
		int cel = card_front(card.flips);
		int width = FULL;
		int alpha = 255;
		if ((world.phase == Phase::ENTERING) && !world.first_stage) {
			const int turned = (world.phase_frame - i);
			if (turned <= 0) {
				continue;
			}
			width = sin256((limit(turned, DEALING_FRAMES) * 64) / DEALING_FRAMES);
		} else if (card.state == Card::State::REMOVED) {
			cel = CARD_REMOVED;
			alpha = REMOVED_ALPHA;
		} else if (card.state == Card::State::FLIPPING) {
			const int half_turn = cos256((card.frame * 128) / Card::FLIP_FRAMES);
			width = ((half_turn < 0) ? -half_turn : half_turn);
			if (card.frame >= HALF_FLIP) {
				cel = (card.flips ? card_front(card.flips - 1) : CARD_REMOVED);
				alpha = (card.flips ? 255 : REMOVED_ALPHA);
			}
		}
		draw.sprite(Sheet::STAGE, card.left, card.top, cel, alpha, 0, width);
	}
}

void StageArt::draw_obstacles(const World &world) {
	for (int i = 0; i < world.obstacle_count; i++) {
		const Obstacle &o = world.obstacles[i];
		int cel = 0;
		if (o.is_turret()) {
			const bool fires = (
				(o.turret == Obstacle::Turret::WARM_UP) ||
				(o.turret == Obstacle::Turret::FIRE)
			);
			if (fires) {
				draw.light(
					EFFECT_GLOW, center_of(o.left), center_of(o.top), 60, 60,
					rgba(CRIMSON, 200)
				);
			}
			cel = (TURRET + fires);
		} else if (o.type == ObstacleType::PORTAL) {
			// The orb sinks into one portal and comes out of the other.
			const Portals &portals = world.portals;
			const int n = ((portals.entered >= 0)
				? world.obstacles[portals.entered].frame
				: 0
			);
			cel = PORTAL;
			if (n && (n < 20) && (i == portals.entered)) {
				cel += ((n < 10) ? 1 : 2);
			} else if ((n >= 20) && (n < 40) && (i == portals.exit)) {
				cel += ((n < 30) ? 2 : 1);
			}
			if (cel != PORTAL) {
				draw.light(
					EFFECT_GLOW, center_of(o.left), center_of(o.top), 72, 72,
					rgba(BLUE, 190)
				);
			}
		} else if (o.type == ObstacleType::BUMPER) {
			cel = BUMPER;
		} else {
			static constexpr int BARS[] = { BAR_TOP, (BAR_TOP + 2), (BAR_TOP + 1), (BAR_TOP + 3) };
			cel = BARS[int(o.type) - int(ObstacleType::BAR_TOP)];
		}
		draw.sprite(Sheet::STAGE, o.left, o.top, cel);
		if (o.frame && !o.is_turret() && (o.type != ObstacleType::PORTAL)) {
			draw.silhouette(
				Sheet::STAGE, o.left, o.top, cel, rgba(WHITE, (200 - (o.frame * 24)))
			);
		}
	}
}

void StageArt::draw_boss(const World &world) {
	const SinGyoku &b = world.boss;
	if (!world.is_boss_stage() || (world.phase >= Phase::BONUS)) {
		return;
	}
	const bool defeated = (world.phase == Phase::DEFEATED);
	if (defeated && (world.phase_frame >= DEFEAT_BURST_FRAME)) {
		return;
	}
	const int alpha = ((world.phase == Phase::ENTERING)
		? ((world.phase_frame * 255) / 160)
		: 255
	);
	if (world.phase == Phase::PLAYING) {
		draw.moving(((b.left - b.left_before) * 16), ((b.top - b.top_before) * 16));
	}
	draw.light(
		EFFECT_GLOW, b.center_x(), b.center_y(), 190, 190,
		rgba(0x5060E0, ((limit(alpha, 255) * (90 + int(40 * pulse(frame, 90)))) / 255))
	);
	const Sheet sheet = boss_sheet(b.form);
	draw.sprite(sheet, b.left, b.top, b.cel, alpha);
	if (defeated) {
		draw.silhouette(sheet, b.left, b.top, b.cel, rgba(WHITE, (world.phase_frame * 3)));
	} else if (b.invincible) {
		constexpr int FLASH_FRAMES = 14;
		draw.silhouette(
			sheet, b.left, b.top, b.cel,
			rgba(WHITE, (((FLASH_FRAMES - b.hit_frame) * 230) / FLASH_FRAMES))
		);
	}
	draw.still();
}

void StageArt::draw_items(const World &world) {
	for (int i = 0; i < 14; i++) {
		const Item &item = world.items[i];
		if ((item.state == Item::State::FREE) || (item.state == Item::State::COLLECTED)) {
			continue;
		}
		const bool is_bomb = (item.type == Item::Type::BOMB);
		const uint32_t color = (is_bomb ? CRIMSON : GOLD);
		const float x = center_of(item.left);
		const float y = center_of(item.top);
		int alpha = 255;
		if (item.state == Item::State::SPLASH) {
			alpha = (item.radius * 5);
			draw.light(
				EFFECT_RING, x, y, (item.radius * 2), (item.radius * 2),
				rgba(color, (260 - (item.radius * 4)))
			);
		} else if (items[i] == item.state) {
			draw.moving(0, ((item.top - item_tops[i]) * 16));
		}
		if (world.phase != Phase::PLAYING) {
			draw.still();
		}
		draw.light(EFFECT_GLOW, x, y, 56, 56, rgba(color, (alpha / 2)));
		draw.sprite(
			Sheet::STAGE, item.left, item.top, (is_bomb ? BOMB_ITEM : POINT_ITEM), alpha
		);
		draw.still();
	}
}

void StageArt::draw_shots(const World &world) {
	for (const auto &shot : world.shots) {
		if (!shot.moving && !shot.decay_frame) {
			continue;
		}
		const int quarter = (shot.moving ? 1 : ((shot.decay_frame / 4) + 2));
		if (shot.moving) {
			draw.moving(0, ((world.phase == Phase::PLAYING) ? (-Shot::SPEED * 16) : 0));
			draw.light(
				EFFECT_GLOW, (shot.left + 8), (shot.top + 10), 26, 36, rgba(CRIMSON, 200)
			);
		}
		draw.sprite(Sheet::STAGE, shot.left, shot.top, SHOT_QUARTERS, 255, quarter);
		draw.still();
	}
}

void StageArt::draw_player(const World &world) {
	const Player &p = world.player;
	if ((world.phase == Phase::HIT) || (world.phase == Phase::GAME_OVER)) {
		const int n = ((world.phase == Phase::HIT) ? world.phase_frame : 0);
		draw.sprite(Sheet::PLAYER, p.left, Player::TOP, PLAYER_MISS);
		// Two of her drift apart, like in the original.
		for (int side = -1; side <= 1; side += 2) {
			draw.sprite(
				Sheet::PLAYER, (p.left + (side * n * 3)), Player::TOP, PLAYER_MISS,
				(n ? (150 - (n * 5)) : 0)
			);
		}
		return;
	}
	const bool moves = (
		(world.phase == Phase::PLAYING) || (world.phase == Phase::WAITING) ||
		(world.phase == Phase::RESPAWNING)
	);
	draw.moving((moves ? ((p.left - p.left_before) * 16) : 0), 0);
	if (p.invincible) {
		// Fades away with the last of her protection.
		const int left = ((world.bomb.active || (p.invincible_frames > 40))
			? 40
			: p.invincible_frames
		);
		draw.light(
			EFFECT_GLOW, p.center_x(), Player::CENTER_Y, 84, 84,
			rgba(0xB070FF, ((left * (110 + int(80 * pulse(frame, 24)))) / 40))
		);
	}
	switch (p.sheet) {
	case Player::Sheet::REGULAR_32X32:
		draw.sprite(Sheet::PLAYER, p.left, Player::TOP, p.cel);
		break;
	case Player::Sheet::ACTION_48X48:
		draw.sprite(Sheet::PLAYER_48X48, (p.left - 8), (Player::TOP - 16), p.cel);
		break;
	case Player::Sheet::SLIDE_48X32:
		draw.sprite(Sheet::PLAYER_48X32, (p.left - 8), Player::TOP, p.cel);
		break;
	}
	draw.still();
}

void StageArt::draw_orb(const World &world) {
	const Orb &orb = world.orb;
	if (orb.in_portal) {
		return;
	}
	if (world.phase == Phase::PLAYING) {
		draw.moving(
			((orb.left - orb.left_before) * 16), ((orb.top - orb.top_before) * 16)
		);
	}
	draw.sprite(Sheet::STAGE, orb.left, orb.top, (ORB + orb.cel()));
	draw.still();
}

// Always on top, so that nothing hides them.
void StageArt::draw_pellets(const World &world) {
	struct Layer { EffectPicture picture; float size; uint32_t color; int alpha; };
	static constexpr Layer LAYERS[] = {
		{ EFFECT_GLOW, 26, 0xFF2048, 150 },
		{ EFFECT_DISC, 14, 0xC80C34, 255 },
		{ EFFECT_DISC, 9, 0xFFFFFF, 255 },
	};
	const bool moves = (world.phase == Phase::PLAYING);
	for (const Layer &layer : LAYERS) {
		for (int i = 0; i < World::PELLETS; i++) {
			const Pellet &p = world.pellets[i];
			if (p.state == Pellet::State::FREE) {
				continue;
			}
			const float x = ((float(p.left) / SUBPIXELS) + (Pellet::SIZE / 2));
			const float y = ((float(p.top) / SUBPIXELS) + (Pellet::SIZE / 2));
			float size = layer.size;
			int alpha = layer.alpha;
			if (p.state == Pellet::State::CLOUD) {
				// Gathers before it flies.
				size *= 1.6f;
				alpha = limit((60 + (p.cloud_frame * 8)), alpha);
			} else if (p.decay_frame) {
				const float left = (1 - (float(p.decay_frame) / (Pellet::DECAY_FRAMES + 1)));
				size *= (2 - left);
				alpha = int(alpha * left);
			}
			if (moves) {
				draw.moving(pellets_moved[i][0], pellets_moved[i][1]);
			}
			draw.tint(layer.picture, x, y, size, size, rgba(layer.color, alpha));
			draw.still();
		}
	}
}

// Two rings of signs close in on the middle, then lights burst out of it.
void StageArt::draw_bomb_signs(const World &world) {
	const Bomb &bomb = world.bomb;
	if (!bomb.active) {
		return;
	}
	constexpr float X = PLAYFIELD_CENTER_X;
	constexpr float Y = 200; // the middle of the original's screen
	const int n = bomb.frame;
	if (n < Bomb::FRAMES_SIGNS) {
		const uint32_t color = rgba(
			(0xFFFFFF - (int(100 * pulse(n, 20)) * 0x010100)), limit((n * 14), 255)
		);
		for (int ring = 0; ring < 2; ring++) {
			const int radius = (500 - (ring * 90) - ((n + 60) * 4));
			uint8_t angle = (ring ? -n : n);
			for (int i = 0; i < BOMB_SIGNS; i++) {
				const int x = (int(X) + ((radius * cos256(angle)) / 256));
				const int y = (int(Y) + ((radius * sin256(angle)) / 256));
				draw.light(EFFECT_GLOW, x, y, 64, 64, rgba(BLUE, limit((n * 8), 170)));
				draw.silhouette(Sheet::BOMB_SIGNS, (x - 16), (y - 16), i, color);
				angle += (256 / BOMB_SIGNS);
			}
		}
		return;
	}
	const int since = (n - Bomb::FRAMES_SIGNS);
	const int left = (Bomb::FRAMES - n);
	draw.light(
		EFFECT_GLOW, X, Y, (200 + (since * 9)), (200 + (since * 9)),
		rgba(0x8090FF, limit((left * 5), 210))
	);
	for (int stack = 0; stack < 3; stack++) {
		const int radius = (since * (6 + stack));
		for (int i = 0; i < 16; i++) {
			const uint8_t angle = ((i * 16) + since);
			draw.light(
				EFFECT_YINYANG, (X + (float(radius * cos256(angle)) / 256)),
				(Y + (float(radius * sin256(angle)) / 256)), 48, 48,
				rgba(((stack == 1) ? 0xFF80A0 : 0x90A8FF), limit((left * 6), 230)),
				((since + i) * 1500)
			);
		}
	}
	// One soft flash, where the original flickers.
	draw.veil(rgba(WHITE, (200 - (since * 14))));
}

void StageArt::update(const World &world) {
	frame++;
	shake *= 0.86f;
	shake = ((shake < 0.3f) ? 0 : shake);
	add_events(world);

	draw.clear();
	draw_cards(world);
	draw_obstacles(world);
	if (world.bomb.active) {
		const int n = world.bomb.frame;
		const int dark = ((n < 20) ? (n * 7) : ((Bomb::FRAMES - n) * 7));
		draw.veil(rgba(NIGHT, limit(dark, 140)));
	}
	draw_boss(world);
	effects.update(draw);
	draw_items(world);
	draw_shots(world);
	if (world.phase != Phase::FINISHED) {
		draw_player(world);
		draw_orb(world);
	}
	draw_pellets(world);
	draw_bomb_signs(world);
	// Every scene and the boss begin in the dark.
	const int entered = (world.is_boss_stage()
		? ((world.phase == Phase::ENTERING) ? world.phase_frame : FADE_IN_FRAMES)
		: frame
	);
	draw.veil(rgba(0x000000, (((FADE_IN_FRAMES - entered) * 255) / FADE_IN_FRAMES)));
	remember(world);
}
