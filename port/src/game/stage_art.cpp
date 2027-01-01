#include "stage_art.hpp"

#include <cmath>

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

Sheet singyoku_sheet(SinGyoku::Form form) {
	switch (form) {
	case SinGyoku::Form::FLASH: return Sheet::SCENE_1;
	case SinGyoku::Form::PERSON: return Sheet::SCENE_2;
	default: return Sheet::SCENE_0;
	}
}

void draw_line(
	DrawList &draw, float x1, float y1, float x2, float y2,
	float thickness, uint32_t color, bool additive
) {
	const float dx = (x2 - x1);
	const float dy = (y2 - y1);
	const float length = std::hypot(dx, dy);
	if (length < 1.0f) {
		return;
	}
	const float cx = ((x1 + x2) * 0.5f);
	const float cy = ((y1 + y2) * 0.5f);
	const int angle = int(std::atan2(dy, dx) * (65536.0f / 6.2831853f));
	if (additive) {
		draw.light(EFFECT_LINE, cx, cy, length, thickness, color, angle);
	} else {
		draw.tint(EFFECT_LINE, cx, cy, length, thickness, color, angle);
	}
}

void draw_square(
	DrawList &draw, int cx, int cy, int radius, uint8_t angle, uint32_t color
) {
	float px[4];
	float py[4];
	for (int i = 0; i < 4; i++) {
		const Vector offset = polar(angle, to_subpixels(radius));
		px[i] = (cx + (float(offset.x) / SUBPIXELS));
		py[i] = (cy + (float(offset.y) / SUBPIXELS));
		angle += 0x40;
	}
	for (int i = 0; i < 4; i++) {
		const int next = ((i + 1) & 3);
		draw_line(draw, px[i], py[i], px[next], py[next], 3.0f, color, true);
	}
}

}

const char *scene_sheet_name(int scene, int slot) {
	if (scene == 0) {
		switch (slot) {
		case 0: return "singyoku";
		case 1: return "singyoku.flash";
		case 2: return "singyoku.form";
		default: return nullptr;
		}
	}
	if (scene == 1) {
		return ((slot == 0) ? "yuugenmagan" : nullptr);
	}
	if (scene == 2) {
		switch (slot) {
		case 0: return "mima";
		case 1: return "mima.anim";
		default: return nullptr;
		}
	}
	if (scene == 3) {
		switch (slot) {
		case 0: return "elis";
		case 1: return "elis.attack";
		case 2: return "elis.bat";
		case 3: return "elis.grc";
		default: return nullptr;
		}
	}
	if (scene == 4) {
		switch (slot) {
		case 0: return "kikuri.soul";
		case 1: return "kikuri.tear";
		case 2: return "kikuri.ripple";
		default: return nullptr;
		}
	}
	if (scene == 5) {
		switch (slot) {
		case 0: return "sariel.shield";
		case 1: return "sariel.wand";
		case 2: return "sariel.dress";
		case 3: return "sariel.vortex";
		case 4: return "sariel.bird";
		case 5: return "sariel.cross";
		case 6: return "sariel.leaf";
		default: return nullptr;
		}
	}
	if (scene == 6) {
		switch (slot) {
		case 0: return "konngara.head";
		case 1: return "konngara.face";
		case 2: return "konngara.aim";
		default: return nullptr;
		}
	}
	return nullptr;
}

void StageArt::start(const World &world) {
	effects.clear();
	shake = 0;
	frame = 0;
	combo_card = -1;
	combo_frames = 0;
	sign[0] = sign[1] = sign[2] = 5;
	remember(world);
	update(world);
}

void StageArt::remember(const World &world) {
	phase = world.phase;
	stage = world.progress.stage;
	boss_hp = world.boss.hp;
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
	if (world.boss.slam_landed) {
		effects.boss_burns(boss_x, PLAYFIELD_BOTTOM);
		shake = 8;
	}
	if ((world.scene_id() == 5) && world.is_boss_stage() && (world.sariel.shake_frames > 0)) {
		shake = ((shake < 5) ? 5 : shake);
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

void StageArt::draw_particles(const World &world) {
	for (const auto &p : world.particles) {
		if (!p.alive) {
			continue;
		}
		draw.moving(p.vx, p.vy);
		draw.light(
			EFFECT_STAR, (float(p.x) / SUBPIXELS), (float(p.y) / SUBPIXELS),
			9, 9, rgba(WHITE, 140)
		);
	}
	draw.still();
}

void StageArt::draw_mima(const World &world) {
	const Boss &b = world.boss;
	const Mima &m = world.mima;
	const bool defeated = (world.phase == Phase::DEFEATED);
	if (defeated && (world.phase_frame >= DEFEAT_BURST_FRAME)) {
		return;
	}
	if (m.darken > 0) {
		draw.veil(rgba(NIGHT, (m.darken * 35)));
	}
	const int alpha = (m.visible
		? 255
		: limit(((m.reveal_h * 255) / (Mima::H / 2)), 255)
	);
	if (alpha > 0) {
		draw.light(
			EFFECT_GLOW, b.center_x(), b.center_y(), 210, 210,
			rgba(0x7050E8, ((alpha * (85 + int(35 * pulse(frame, 90)))) / 255))
		);
		if (!m.visible && !defeated) {
			const float ring = (30.0f + (m.reveal_h * 1.9f));
			draw.light(EFFECT_RING, b.center_x(), b.center_y(), ring, ring, rgba(0xB090FF, 160));
		}
		draw.sprite(Sheet::SCENE_0, b.left, b.top, 0, alpha);
		const bool show_anim = (m.visible && (m.casting || m.meteor_active));
		const int anim_cel = (m.casting ? 0 : (1 + ((m.frame / 8) % 4)));
		if (show_anim) {
			draw.sprite(Sheet::SCENE_1, b.left, (b.top + Mima::ANIM_TOP), anim_cel, alpha);
		}
		if (defeated) {
			const uint32_t flash = rgba(WHITE, (world.phase_frame * 3));
			draw.silhouette(Sheet::SCENE_0, b.left, b.top, 0, flash);
			if (show_anim) {
				draw.silhouette(Sheet::SCENE_1, b.left, (b.top + Mima::ANIM_TOP), anim_cel, flash);
			}
		} else if (b.invincible) {
			constexpr int FLASH_FRAMES = 14;
			const uint32_t flash = rgba(WHITE, (((FLASH_FRAMES - b.hit_frame) * 230) / FLASH_FRAMES));
			draw.silhouette(Sheet::SCENE_0, b.left, b.top, 0, flash);
			if (show_anim) {
				draw.silhouette(Sheet::SCENE_1, b.left, (b.top + Mima::ANIM_TOP), anim_cel, flash);
			}
		}
	}
	if (m.square_count >= 1) {
		draw_square(
			draw, b.center_x(), b.center_y(), m.square_radius, m.square_angle,
			rgba(WHITE, 210)
		);
	}
	if (m.square_count >= 2) {
		draw_square(
			draw, b.center_x(), b.center_y(), m.square_radius,
			uint8_t(0 - m.square_angle), rgba(0xC0B0FF, 200)
		);
	}
	// Pillar warnings stay behind bullets.
	if ((m.phase == 3) && (m.pattern == 0)) {
		for (int i = 0; i < Mima::PILLARS; i++) {
			const int t = m.pillar_time[i];
			if (t <= 32) {
				continue;
			}
			const float px = float(m.pillar_x[i]);
			draw.light(
				EFFECT_RING, px, PLAYFIELD_BOTTOM, (t * 2.0f), (t * 2.0f),
				rgba(WHITE, 190)
			);
			draw_line(
				draw, Mima::BASE_CENTER_X, Mima::BASE_CENTER_Y,
				px, PLAYFIELD_BOTTOM, 3.0f, rgba(0x7088FF, 150), true
			);
		}
	}
}

void StageArt::draw_kikuri(const World &world) {
	const Boss &b = world.boss;
	const Kikuri &k = world.kikuri;
	const bool defeated = (world.phase == Phase::DEFEATED);
	if (defeated && (world.phase_frame >= DEFEAT_BURST_FRAME)) {
		return;
	}
	// Entrance barn-door veil and expanding rings.
	if (world.phase == Phase::ENTERING) {
		const int n = world.phase_frame;
		if (n < 70) {
			draw.veil(rgba(0x000000, (((70 - n) * 200) / 70)));
		} else {
			for (int r = 0; r < 3; r++) {
				const int size = (((n - 70) * 6) + (r * 90));
				const int alpha = limit((220 - ((n - 70) * 3)), 220);
				draw.light(
					EFFECT_RING, Kikuri::DISC_X, Kikuri::DISC_Y,
					float(size), float(size), rgba(0xD0A0FF, alpha)
				);
			}
		}
	}
	// Light ball shifts from cool lavender to warm gold during phase 3.
	const int w = k.lightball_warmth;
	const uint32_t ball_color = (
		(uint32_t(0xA0 + (w * 19)) << 16) |
		(uint32_t(0xB0 + (w * 2)) << 8) |
		uint32_t(0xFF - (w * 25))
	);
	draw.light(
		EFFECT_GLOW, Kikuri::LIGHTBALL_X, Kikuri::LIGHTBALL_Y, 96, 96,
		rgba(ball_color, (110 + int(45 * pulse(frame, 60))))
	);
	if (defeated) {
		draw.light(
			EFFECT_GLOW, Kikuri::DISC_X, Kikuri::DISC_Y, 240, 240,
			rgba(WHITE, limit((world.phase_frame * 3), 240))
		);
	} else if (b.invincible) {
		constexpr int FLASH_FRAMES = 14;
		const int a = (((FLASH_FRAMES - b.hit_frame) * 220) / FLASH_FRAMES);
		if (a > 0) {
			draw.light(EFFECT_GLOW, Kikuri::DISC_X, Kikuri::DISC_Y, 210, 210, rgba(WHITE, a));
			draw.light(EFFECT_RING, Kikuri::DISC_X, Kikuri::DISC_Y, 175, 175, rgba(0xFFE0FF, a));
		}
	}
	for (const auto &s : k.souls) {
		if (!s.active) {
			continue;
		}
		draw.moving(((s.left - s.left_before) * 16), ((s.top - s.top_before) * 16));
		draw.light(EFFECT_GLOW, s.center_x(), s.center_y(), 64, 64, rgba(0xC080FF, 160));
		draw.sprite(Sheet::SCENE_0, s.left, s.top, s.cel);
	}
	draw.still();
}

void StageArt::draw_kikuri_hazards(const World &world) {
	if (!world.is_boss_stage() || (world.scene_id() != 4) || (world.phase >= Phase::BONUS)) {
		return;
	}
	const bool moves = (world.phase == Phase::PLAYING);
	for (const auto &t : world.kikuri.tears) {
		if (t.frame == 0) {
			continue;
		}
		if (t.top <= Kikuri::TEAR_TOP_MAX) {
			if (moves) {
				draw.moving(((t.left - t.left_before) * 16), ((t.top - t.top_before) * 16));
			}
			draw.light(
				EFFECT_GLOW, (t.left + 8), (t.top + 8), 32, 32, rgba(0xFF70B0, 170)
			);
			draw.sprite(Sheet::SCENE_1, t.left, t.top, 0);
			draw.still();
			continue;
		}
		// Draw expanding floor ripple columns cleanly without alignment gaps.
		const auto draw_column = [&](int x, int step) {
			if ((step < 0) || (step > 10)) {
				return;
			}
			const int rise = ((step == 0)
				? 0
				: ((step <= 5) ? (8 * (step - 1)) : (8 * (9 - step)))
			);
			const int top = (Kikuri::TEAR_TOP_MAX - rise);
			const int quarter = ((step == 0)
				? 1
				: ((step <= 4) ? 2 : ((step <= 9) ? 1 : 4))
			);
			draw.light(
				EFFECT_GLOW, (x + 8), (PLAYFIELD_BOTTOM - 10), 40, 40,
				rgba(0xFF5090, 170)
			);
			if (quarter != 4) {
				draw.sprite(Sheet::SCENE_2, x, top, 0, 255, quarter);
			}
		};
		const int f = t.frame;
		if (f < 55) {
			draw_column(t.left, (f / 5));
		}
		if ((f >= 10) && (f < 65)) {
			const int s = ((f - 10) / 5);
			draw_column((t.left - 16), s);
			draw_column((t.left + 16), s);
		}
		if ((f >= 20) && (f < 75)) {
			const int s = ((f - 20) / 5);
			draw_column((t.left - 32), s);
			draw_column((t.left + 32), s);
		}
	}
}

// During slash frames 0..5 the pre-baked GRZ image replaces Konngara's head.
static bool konngara_shows_head(const World &world) {
	const int picture = world.konngara.bg_picture;
	return (
		world.is_boss_stage() && (world.scene_id() == 6) && (world.phase < Phase::DEFEATED) &&
		((picture < 0) || (picture == 6))
	);
}

// The head's pictures contain the background behind them. They have to be drawn
// before anything that darkens or lights the background, or a square appears.
void StageArt::draw_konngara_head(const World &world) {
	if (!konngara_shows_head(world)) {
		return;
	}
	const Konngara &k = world.konngara;
	const int dir = int(k.face_dir);
	draw.sprite(Sheet::SCENE_0, Konngara::HEAD_LEFT, Konngara::HEAD_TOP, dir);
	if ((k.face_expr == Konngara::FaceExpr::CLOSED) || (k.face_expr == Konngara::FaceExpr::GLARE)) {
		draw.sprite(
			Sheet::SCENE_1, Konngara::FACE_LEFT, Konngara::FACE_TOP,
			(((int(k.face_expr) - 1) * 3) + dir)
		);
	} else if (k.face_expr == Konngara::FaceExpr::AIM) {
		draw.sprite(Sheet::SCENE_2, Konngara::FACE_LEFT, Konngara::FACE_TOP, dir);
	}
	draw.light(
		EFFECT_GLOW, (Konngara::HEAD_LEFT + 40), (Konngara::HEAD_TOP + 64),
		180, 180, rgba(0xC03050, (45 + int(20 * pulse(frame, 80))))
	);
}

void StageArt::draw_konngara(const World &world) {
	const Boss &b = world.boss;
	const Konngara &k = world.konngara;
	const bool defeated = (world.phase == Phase::DEFEATED);
	if (defeated) {
		// Soft flash across Kuji frames instead of harsh black/white strobe.
		if (world.phase_frame < 90) {
			draw.veil(rgba(WHITE, (k.siddham_flash * 16)));
		} else {
			draw.veil(rgba(0x000000, (((world.phase_frame - 90) * 255) / 90)));
		}
		return;
	}
	if (world.phase == Phase::ENTERING) {
		if (world.phase_frame < 60) {
			draw.veil(rgba(0x000000, (((60 - world.phase_frame) * 230) / 60)));
		}
	}
	if (b.invincible && konngara_shows_head(world)) {
		// A soft light, because a silhouette would show the picture's square.
		constexpr int FLASH_FRAMES = 14;
		const int alpha = (((FLASH_FRAMES - b.hit_frame) * 200) / FLASH_FRAMES);
		draw.light(
			EFFECT_GLOW, (Konngara::HEAD_LEFT + 40), (Konngara::HEAD_TOP + 64),
			170, 210, rgba(WHITE, alpha)
		);
	}
	if (k.siddham_flash > 0) {
		draw.light(
			EFFECT_GLOW, PLAYFIELD_CENTER_X, (PLAYFIELD_TOP + (PLAYFIELD_H / 2)),
			340, 260, rgba(0xA0E8FF, (k.siddham_flash * 14))
		);
	}
	if (k.diamond_active) {
		for (int i = 0; i < k.diamond_count; i++) {
			draw.light(
				EFFECT_STAR, (k.diamond_x[i] + 4), (k.diamond_y[i] + 4),
				26, 26, rgba(0x80D0FF, 230)
			);
		}
	}
	if (k.swordray_active) {
		draw_line(
			draw, Konngara::SWORD_X, Konngara::SWORD_Y,
			k.swordray_x, k.swordray_y, 3.0f, rgba(0xFFB060, 190), true
		);
	}
}

void StageArt::draw_konngara_hazards(const World &world) {
	if (!world.is_boss_stage() || (world.scene_id() != 6) || (world.phase >= Phase::BONUS)) {
		return;
	}
	for (const auto &s : world.konngara.snakes) {
		if (!s.active) {
			continue;
		}
		for (int j = (Konngara::SNAKE_TRAIL - 1); j >= 1; j--) {
			draw.light(
				EFFECT_STAR, (s.left[j] + 4), (s.top[j] + 4),
				16, 16, rgba(0x70A8FF, (210 - (j * 30)))
			);
		}
		draw.tint(EFFECT_DISC, (s.left[0] + 4), (s.top[0] + 4), 14, 14, rgba(0x70D0FF, 240));
		draw.tint(EFFECT_STAR, (s.left[0] + 4), (s.top[0] + 4), 22, 22, rgba(WHITE, 255));
	}
}

// The original changes the colour in steps, and lets it overflow. Here it always
// moves softly to where it has to be.
void StageArt::blend_sign_color(const World &world) {
	sign_color = 0xFF000000;
	for (int i = 0; i < 3; i++) {
		const int value = world.yuugenmagan.sign_color[i];
		const float target = ((value < 0) ? 0 : ((value > 15) ? 15 : value));
		sign[i] += ((target - sign[i]) * 0.12f);
		sign_color |= (uint32_t((sign[i] * 17) + 0.5f) << (i * 8));
	}
}

void StageArt::draw_yuugenmagan(const World &world) {
	const YuugenMagan &y = world.yuugenmagan;
	const bool defeated = (world.phase == Phase::DEFEATED);
	if (defeated && (world.phase_frame >= DEFEAT_BURST_FRAME)) {
		return;
	}
	const int alpha = ((world.phase == Phase::ENTERING)
		? limit(((world.phase_frame * 255) / 80), 255)
		: 255
	);
	for (const auto &e : y.eyes) {
		if (e.cel == YuugenMagan::HIDDEN) {
			continue;
		}
		if (e.hitbox_active) {
			draw.light(
				EFFECT_GLOW, e.center_x(), e.center_y(), 92, 74,
				rgba(0xA050FF, (75 + int(35 * pulse(frame, 50))))
			);
		}
		draw.sprite(Sheet::SCENE_0, e.left, e.top, e.cel, alpha);
		if (defeated) {
			draw.silhouette(Sheet::SCENE_0, e.left, e.top, e.cel, rgba(WHITE, (world.phase_frame * 3)));
		} else if (world.boss.invincible && e.hitbox_active) {
			constexpr int FLASH_FRAMES = 14;
			draw.silhouette(
				Sheet::SCENE_0, e.left, e.top, e.cel,
				rgba(WHITE, (((FLASH_FRAMES - world.boss.hit_frame) * 200) / FLASH_FRAMES))
			);
		}
	}
}

void StageArt::draw_yuugenmagan_hazards(const World &world) {
	if (!world.is_boss_stage() || (world.scene_id() != 1) || (world.phase >= Phase::BONUS)) {
		return;
	}
	const YuugenMagan &y = world.yuugenmagan;
	for (int i = 0; i < y.line_count; i++) {
		const auto &l = y.lines[i];
		if (!l.active) {
			continue;
		}
		const uint32_t outer = (l.vertical ? 0xA050FF : 0x60A0FF);
		const float core = (l.vertical ? 4.0f : 3.5f);
		draw_line(draw, l.x1, l.y1, l.x2, l.y2, 16.0f, rgba(outer, 130), true);
		draw_line(draw, l.x1, l.y1, l.x2, l.y2, 7.0f, rgba(0xE0C8FF, 230), false);
		draw_line(draw, l.x1, l.y1, l.x2, l.y2, core, rgba(WHITE, 255), false);
	}
}

void StageArt::draw_elis(const World &world) {
	const Elis &e = world.elis;
	const bool defeated = (world.phase == Phase::DEFEATED);
	if (defeated && (world.phase_frame >= DEFEAT_BURST_FRAME)) {
		return;
	}
	if (world.phase == Phase::ENTERING) {
		for (int i = 0; i < 2; i++) {
			const uint8_t a = uint8_t((world.phase_frame * 6) + (i * 128));
			const Vector v = polar(a, to_subpixels(96));
			draw.light(
				EFFECT_RING, (Elis::BASE_CENTER_X + to_pixel(v.x)), (Elis::BASE_CENTER_Y - 14 + to_pixel(v.y)),
				44, 44, rgba(0xC080FF, 200)
			);
		}
		if (world.phase_frame > 60) {
			draw.sprite(Sheet::SCENE_0, e.girl_left, e.girl_top, 0, limit(((world.phase_frame - 60) * 3), 255));
		}
		return;
	}
	if (e.circle_active) {
		draw.light(EFFECT_RING, e.circle_cx, e.circle_cy, (e.circle_r * 2.0f), (e.circle_r * 2.0f), rgba(0xE0C0FF, 190));
	}
	if (e.star_active) {
		const auto pt = [&](uint8_t a) {
			const Vector v = polar(a, to_subpixels(Elis::BIG_CIRCLE_R));
			return std::pair<float, float>(e.girl_center_x() + to_pixel(v.x), e.girl_center_y() + to_pixel(v.y));
		};
		const auto seg = [&](uint8_t a1, uint8_t a2) {
			const auto p1 = pt(a1), p2 = pt(a2);
			draw_line(draw, p1.first, p1.second, p2.first, p2.second, 3.0f, rgba(0xFFD0FF, 210), true);
		};
		seg(0xC0, 0x16); seg(0xC0, 0x6A); seg(0x16, 0x6A);
		seg(0x40, 0x96); seg(0x40, 0xEA); seg(0x96, 0xEA);
	}
	for (const auto &s : e.stars) {
		if (s.active) draw.light(EFFECT_STAR, s.left + 4, s.top + 4, 20, 20, rgba(0xFFE080, 220));
	}
	for (const auto &r : e.rifts) {
		if (r.active) draw.silhouette(Sheet::SCENE_3, r.left, r.top, r.cel, rgba(0xD080FF, 220));
	}
	for (const auto &s : e.spheres) {
		if (s.active) draw.silhouette(Sheet::SCENE_3, s.left, s.top, s.cel, rgba(0xD080FF, 220));
	}
	if (!e.visible) {
		return;
	}
	const Sheet sheet = ((e.sheet == Elis::SHEET_BAT) ? Sheet::SCENE_2 : ((e.sheet == Elis::SHEET_ATTACK) ? Sheet::SCENE_1 : Sheet::SCENE_0));
	const int bx = ((e.form == Elis::BAT) ? e.bat_left : e.girl_left);
	const int by = ((e.form == Elis::BAT) ? e.bat_top : e.girl_top);
	draw.sprite(sheet, bx, by, e.cel);
	if (defeated) {
		draw.silhouette(sheet, bx, by, e.cel, rgba(WHITE, (world.phase_frame * 3)));
	} else if (world.boss.invincible) {
		constexpr int FLASH_FRAMES = 14;
		draw.silhouette(sheet, bx, by, e.cel, rgba(WHITE, (((FLASH_FRAMES - world.boss.hit_frame) * 230) / FLASH_FRAMES)));
	}
}

void StageArt::draw_elis_hazards(const World &world) {
	if (!world.is_boss_stage() || (world.scene_id() != 3) || (world.phase >= Phase::BONUS)) {
		return;
	}
	const Elis &e = world.elis;
	if (e.safety_active) {
		const float cx = (e.safety_target_left + (Player::W / 2));
		const float cy = Player::CENTER_Y;
		draw.light(EFFECT_RING, cx, cy, (Elis::BIG_CIRCLE_R * 2.0f), (Elis::BIG_CIRCLE_R * 2.0f), rgba(WHITE, 255));
	}
}

// The moving parts of the picture in the background, which a bomb darkens too.
void StageArt::draw_sariel_parts(const World &world) {
	const Sariel &s = world.sariel;
	if (
		!world.is_boss_stage() || (world.scene_id() != 5) ||
		(world.phase == Phase::DEFEATED) || (world.phase == Phase::ENTERING) ||
		(s.phase >= Sariel::PHASE_FORM1_DEFEATED)
	) {
		return;
	}
	draw.sprite(Sheet::SCENE_0, Sariel::SHIELD_LEFT, Sariel::SHIELD_TOP, s.shield_cel);
	draw.sprite(Sheet::SCENE_2, Sariel::DRESS_LEFT, Sariel::DRESS_TOP, s.dress_cel);
	if (s.wand_cel >= 0) {
		draw.sprite(Sheet::SCENE_1, Sariel::WAND_LEFT, Sariel::WAND_TOP, s.wand_cel);
	}
}

void StageArt::draw_sariel(const World &world) {
	const Boss &b = world.boss;
	const Sariel &s = world.sariel;
	const bool defeated = (world.phase == Phase::DEFEATED);
	if (defeated) {
		if (world.phase_frame >= 120) {
			draw.veil(rgba(0x000000, (((world.phase_frame - 120) * 255) / 60)));
		} else {
			draw.light(
				EFFECT_GLOW, Sariel::SEAL_CENTER_X, Sariel::SEAL_CENTER_Y,
				300, 300, rgba(WHITE, ((120 - world.phase_frame) * 2))
			);
		}
		return;
	}
	if (world.phase == Phase::ENTERING) {
		const int n = world.phase_frame;
		if (n < 40) {
			draw.veil(rgba(0x000000, (((40 - n) * 220) / 40)));
		}
		for (int i = 0; i < 3; i++) {
			const int size = ((n * 4) + (i * 80));
			const int alpha = limit((200 - n), 200);
			draw.light(
				EFFECT_RING, Sariel::SEAL_CENTER_X, Sariel::SEAL_CENTER_Y,
				float(size), float(size), rgba(0xE0C0FF, alpha)
			);
		}
		return;
	}
	if (s.phase == Sariel::PHASE_FORM1_DEFEATED) {
		if (s.flash_frames > 0) {
			draw.veil(rgba(WHITE, limit((s.flash_frames * 5), 200)));
		}
		if (s.bg_trans_progress > 0) {
			draw.veil(rgba(0xE0E8FF, ((s.bg_trans_progress * 180) / 100)));
		}
		return;
	}
	// Ambient sparks behind sprites.
	for (const auto &sp : s.sparks) {
		if (sp.active) {
			draw.light(EFFECT_STAR, sp.x, sp.y, 10, 10, rgba(0xE0C8FF, 180));
		}
	}
	if (s.phase < Sariel::PHASE_FORM1_DEFEATED) {
		if (b.invincible) {
			constexpr int FLASH_FRAMES = 14;
			const int a = (((FLASH_FRAMES - b.hit_frame) * 230) / FLASH_FRAMES);
			if (a > 0) {
				const uint32_t flash = rgba(WHITE, a);
				// Soft lights, because silhouettes would show the pictures' squares.
				draw.light(
					EFFECT_GLOW, (Sariel::DRESS_LEFT + 64), (Sariel::DRESS_TOP + 48),
					230, 210, flash
				);
				draw.light(
					EFFECT_GLOW, (Sariel::FACE_LEFT + (Sariel::FACE_W / 2)),
					(Sariel::FACE_TOP + (Sariel::FACE_H / 2)), 96, 96, flash
				);
			}
		}
		if (s.bg_trans_progress > 0) {
			const int alpha = ((s.bg_trans_progress < 50)
				? ((s.bg_trans_progress * 180) / 50)
				: (((100 - s.bg_trans_progress) * 180) / 50)
			);
			draw.veil(rgba(0xB8C8FF, alpha));
		}
		for (int i = 0; i < Sariel::LASER_SPAWNERS; i++) {
			if (s.spawner_active[i] && (s.spawner_r[i] > 0)) {
				const float d = float(s.spawner_r[i] * 2);
				draw.light(EFFECT_RING, s.spawner_x[i], s.spawner_y[i], d, d, rgba(0xC070FF, 220));
			}
		}
		for (const auto &v : s.vortices) {
			if (v.active) {
				draw.sprite(Sheet::SCENE_3, v.left, v.top, (s.frame % 3));
			}
		}
		for (int i = 0; i < s.egg_count; i++) {
			draw.sprite(Sheet::SCENE_4, s.eggs[i].left, s.eggs[i].top, 0);
		}
		if (s.cross_active) {
			draw.sprite(Sheet::SCENE_5, (s.cross_x / 16), (s.cross_y / 16), s.cross_cel);
		}
	} else {
		// Form 2 gentle warm background pulse.
		if (s.pulse_level > 0) {
			draw.light(
				EFFECT_GLOW, Sariel::SEAL_CENTER_X, Sariel::SEAL_CENTER_Y,
				360, 280, rgba(0xFFD0A0, (s.pulse_level * 12))
			);
		}
		if (s.dotted_active && (s.dotted_r > 0)) {
			const float d = float(s.dotted_r * 2);
			draw.light(
				EFFECT_RING, Sariel::SEAL_CENTER_X, Sariel::SEAL_CENTER_Y,
				d, d, rgba(WHITE, 190)
			);
		}
		if (b.invincible) {
			constexpr int FLASH_FRAMES = 14;
			const int a = (((FLASH_FRAMES - b.hit_frame) * 230) / FLASH_FRAMES);
			if (a > 0) {
				draw.light(
					EFFECT_GLOW, (Sariel::FACE_LEFT + (Sariel::FACE_W / 2)),
					(Sariel::FACE_TOP + (Sariel::FACE_H / 2)), 112, 112, rgba(WHITE, a)
				);
			}
		}
	}
	if (s.ray_active) {
		if (s.ray_sym) {
			const int rx = ((PLAYFIELD_RIGHT - 1) - s.ray_tx);
			draw_line(draw, s.ray_ox, s.ray_oy, s.ray_tx, s.ray_ty, 2.5f, rgba(WHITE, 210), true);
			draw_line(draw, s.ray_ox, s.ray_oy, rx, s.ray_ty, 2.5f, rgba(WHITE, 210), true);
			if (s.debris_active) {
				draw.sprite(Sheet::SCENE_3, (s.ray_tx - 16), (s.ray_ty - 16), s.ray_debris_cel);
				draw.sprite(Sheet::SCENE_3, (rx - 16), (s.ray_ty - 16), s.ray_debris_cel);
			}
		} else {
			draw_line(draw, s.ray_ox, s.ray_oy, s.ray_tx, s.ray_ty, 2.5f, rgba(WHITE, 210), true);
		}
	}
}

void StageArt::draw_sariel_hazards(const World &world) {
	if (!world.is_boss_stage() || (world.scene_id() != 5) || (world.phase >= Phase::BONUS)) {
		return;
	}
	const Sariel &s = world.sariel;
	// Birds (hatching and flying).
	for (const auto &bird : s.birds) {
		if (!bird.active) {
			continue;
		}
		int cel = 0;
		if (bird.hatch_time > 0) {
			const int elapsed = (bird.hatch_frames - bird.hatch_time);
			cel = (1 + ((elapsed * 5) / bird.hatch_frames));
			if (cel > 5) {
				cel = 5;
			}
		} else {
			cel = (6 + ((s.frame / 5) % 2));
		}
		draw.light(EFFECT_GLOW, (bird.left + 16), (bird.top + 16), 38, 38, rgba(0xC0D8FF, 150));
		draw.sprite(Sheet::SCENE_4, int(bird.left), int(bird.top), cel);
	}
	// Detonating snowflake.
	if (s.flake_phase == 2) {
		draw.light(EFFECT_STAR, (s.flake_x / 16.0f), (s.flake_y / 16.0f), 26, 26, rgba(WHITE, 240));
	} else if (s.flake_phase >= 3) {
		const float fx = (s.flake_x / 16.0f);
		const float fy = float(Player::CENTER_Y);
		if (s.flake_r1 > 0) {
			draw.light(EFFECT_RING, fx, fy, float(s.flake_r1 * 2), float(s.flake_r2 * 2), rgba(0x90E0FF, 220));
			draw.light(EFFECT_RING, fx, fy, float(s.flake_r2 * 2), float(s.flake_r1 * 2), rgba(0x90E0FF, 220));
		}
		if (s.flake_ri > 0) {
			draw.light(EFFECT_RING, fx, fy, float(s.flake_ri * 2), float(s.flake_ri * 2), rgba(WHITE, 235));
		}
		draw.light(EFFECT_STAR, float(s.flake_star_x), float(s.flake_star_y), 20, 20, rgba(WHITE, 240));
	}
	// Swaying leaves (Form 2).
	for (const auto &lf : s.leaves) {
		if (lf.state == 0) {
			continue;
		}
		const float lx = (lf.x / 10.0f);
		const float ly = (lf.y / 10.0f);
		if (lf.state == 1) {
			draw.light(EFFECT_STAR, lx, ly, 16, 16, rgba(0xFFE0B0, 220));
		} else if (lf.state <= 4) {
			// Original forgot to convert subpixels to pixels here; render centered properly.
			draw.sprite(Sheet::SCENE_6, int(lx - 16), int(ly - 16), (lf.state - 2));
		} else {
			draw.light(EFFECT_DISC, lx, ly, 10, 10, rgba(0xFFE8B0, 220));
			draw.light(EFFECT_STAR, lx, ly, 18, 18, rgba(WHITE, 240));
		}
	}
}

void StageArt::draw_boss(const World &world) {
	const Boss &b = world.boss;
	if (!world.is_boss_stage() || (world.phase >= Phase::BONUS)) {
		return;
	}
	if (world.scene_id() == 1) {
		draw_yuugenmagan(world);
		return;
	}
	if (world.scene_id() == 2) {
		draw_mima(world);
		return;
	}
	if (world.scene_id() == 3) {
		draw_elis(world);
		return;
	}
	if (world.scene_id() == 4) {
		draw_kikuri(world);
		return;
	}
	if (world.scene_id() == 5) {
		draw_sariel(world);
		return;
	}
	if (world.scene_id() == 6) {
		draw_konngara(world);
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
	Sheet sheet = Sheet::SCENE_0;
	int cel = 0;
	switch (world.scene_id()) {
	case 0:
		sheet = singyoku_sheet(world.singyoku.form);
		cel = world.singyoku.cel;
		break;
	default:
		draw.still();
		return;
	}
	draw.sprite(sheet, b.left, b.top, cel, alpha);
	if (defeated) {
		draw.silhouette(sheet, b.left, b.top, cel, rgba(WHITE, (world.phase_frame * 3)));
	} else if (b.invincible) {
		constexpr int FLASH_FRAMES = 14;
		draw.silhouette(
			sheet, b.left, b.top, cel,
			rgba(WHITE, (((FLASH_FRAMES - b.hit_frame) * 230) / FLASH_FRAMES))
		);
	}
	draw.still();
}

void StageArt::draw_pillars(const World &world) {
	if (!world.is_boss_stage() || (world.scene_id() != 2) || (world.phase >= Phase::BONUS)) {
		return;
	}
	const Mima &m = world.mima;
	if ((m.phase != 3) || (m.pattern != 0)) {
		return;
	}
	for (int i = 0; i < Mima::PILLARS; i++) {
		const int t = m.pillar_time[i];
		if ((t <= 16) || (t > 32)) {
			continue;
		}
		const float px = float(m.pillar_x[i]);
		const float h = float(16 * (34 - t));
		const float top = (PLAYFIELD_BOTTOM - h);
		draw_line(draw, px, PLAYFIELD_BOTTOM, px, top, 42, rgba(CRIMSON, 170), true);
		draw_line(draw, px, PLAYFIELD_BOTTOM, px, top, 24, rgba(0xFF4060, 240), false);
		draw_line(draw, px, PLAYFIELD_BOTTOM, px, top, 12, rgba(WHITE, 255), false);
	}
}

void StageArt::draw_missiles(const World &world) {
	const bool moves = (world.phase == Phase::PLAYING);
	for (const auto &m : world.missiles) {
		if (m.state == Missile::State::FREE) {
			continue;
		}
		const int x = to_pixel(m.left);
		const int y = to_pixel(m.top);
		if (moves) {
			draw.moving((m.left - m.left_before), (m.top - m.top_before));
		}
		if (m.state == Missile::State::MOVING) {
			const uint8_t angle = angle_towards(0, 0, m.vx, m.vy);
			const int cel = (angle >> 6);
			const int quarter = (((angle >> 4) & 3) + 1);
			draw.light(EFFECT_GLOW, (x + 8), (y + 8), 34, 34, rgba(0xFF8040, 170));
			draw.sprite(Sheet::MISSILES, x, y, cel, 255, quarter);
		} else {
			const int quarter = ((m.hit_frame < 2) ? (m.hit_frame + 1) : 2);
			draw.light(EFFECT_GLOW, (x + 8), (y + 8), 44, 44, rgba(GOLD, 220));
			draw.sprite(Sheet::MISSILES, x, y, 4, 255, quarter);
		}
		draw.still();
	}
}

void StageArt::draw_lasers(const World &world) {
	for (const auto &l : world.lasers) {
		if (!l.alive) {
			continue;
		}
		const float x1 = (float(l.start_x) / 256.0f);
		const float y1 = (float(l.start_y) / 256.0f);
		const float x2 = (float(l.end_x) / 256.0f);
		const float y2 = (float(l.end_y) / 256.0f);
		const float w = float(l.width ? l.width : 4);
		const uint32_t outer = ((l.color == 10) ? 0xFF5080 : 0x60A0FF);
		const uint32_t mid = ((l.color == 10) ? 0xFFB0C8 : 0xC0D8FF);
		draw_line(draw, x1, y1, x2, y2, (w * 4.0f), rgba(outer, 140), true);
		draw_line(draw, x1, y1, x2, y2, (w * 1.8f), rgba(mid, 235), false);
		draw_line(draw, x1, y1, x2, y2, w, rgba(WHITE, 255), false);
	}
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

	if (world.is_boss_stage() && (world.scene_id() == 1)) {
		blend_sign_color(world);
	}

	draw.clear();
	draw_cards(world);
	draw_obstacles(world);
	draw_konngara_head(world);
	draw_sariel_parts(world);
	if (world.bomb.active) {
		const int n = world.bomb.frame;
		const int dark = ((n < 20) ? (n * 7) : ((Bomb::FRAMES - n) * 7));
		draw.veil(rgba(NIGHT, limit(dark, 140)));
	}
	draw_particles(world);
	draw_boss(world);
	effects.update(draw);
	draw_items(world);
	draw_shots(world);
	if (world.phase != Phase::FINISHED) {
		draw_player(world);
		draw_orb(world);
	}
	draw_pillars(world);
	draw_kikuri_hazards(world);
	draw_konngara_hazards(world);
	draw_yuugenmagan_hazards(world);
	draw_elis_hazards(world);
	draw_sariel_hazards(world);
	draw_missiles(world);
	draw_lasers(world);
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
