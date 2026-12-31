#include "world.hpp"

namespace {

constexpr int SCORE_MAX = 25600;
constexpr int FLIPS_PER_ITEM = 10;
constexpr int FLIPS_PER_BOMB = 140;
constexpr int REVENGE_FRAME = 25; // Lunatic: a flipped card fires a pellet

}

void World::cards_init() {
	const StageTiles &tiles = scene.stages[stage_in_scene()];
	card_count = 0;
	if (is_boss_stage()) {
		return;
	}
	for (int i = 0; i < TILES; i++) {
		if (tiles.flips[i]) {
			cards[card_count++] = {
				Card::State::ALIVE, uint8_t(tiles.flips[i] - 1), 0,
				int16_t((i % TILES_X) * TILE),
				int16_t(PLAYFIELD_TOP + ((i / TILES_X) * TILE)), 0
			};
		}
	}
}

void World::cards_hit() {
	for (int i = 0; i < card_count; i++) {
		if (cards[i].state != Card::State::ALIVE) {
			continue;
		}
		// The orb's place while it is inside a portal counts, too. Quirk.
		const bool bombed = (
			bomb.damaging && ((bomb.frame % card_count) == i) &&
			((random.next15() % 4) != 0)
		);
		if (orb_touches_tile(cards[i].left, cards[i].top) || bombed) {
			cards_flip(i);
		}
	}
}

void World::cards_flip(int i) {
	Card &card = cards[i];
	card.state = Card::State::FLIPPING;
	const int per_combo = ((progress.rank == Rank::LUNATIC) ? 35 : 20);
	const int scene_number = (progress.stage / STAGES_PER_SCENE);
	const int score = (((scene_number + 1) * 100) + (combo * combo * per_combo));
	card.score = ((score > SCORE_MAX) ? SCORE_MAX : score);
	progress.score += card.score;
	combo++;
	combo_max = ((combo > combo_max) ? combo : combo_max);

	const bool drops_item = ((flip_cycle++ % FLIPS_PER_ITEM) == 0);
	if (drops_item) {
		auto type = Item::Type::POINT;
		if (flip_cycle >= FLIPS_PER_BOMB) {
			flip_cycle = 1;
			if (!bomb.damaging) {
				type = Item::Type::BOMB;
			}
		}
		items_add(type, card.left, card.top);
	}
	play_sound(SOUND_CARD);
}

bool World::cards_update() {
	int removed = 0;
	for (int i = 0; i < card_count; i++) {
		Card &card = cards[i];
		if (card.state == Card::State::FLIPPING) {
			card.frame++;
			if ((card.frame == REVENGE_FRAME) && (progress.rank == Rank::LUNATIC)) {
				constexpr int CENTER = ((TILE - Pellet::SIZE) / 2);
				const bool early = (progress.stage < ((2 * STAGES_PER_SCENE) - 1));
				pellets_add_group(
					(card.left + CENTER), (card.top + CENTER),
					(early ? PelletGroup::AIMED_1 : PelletGroup::RANDOM_AIMED_1), 56
				);
			}
			if (card.frame > Card::SCORE_LAST_FRAME) {
				card.score = 0;
			}
			if (card.frame >= Card::FLIP_FRAMES) {
				card.frame = 0;
				card.state = (
					card.flips ? Card::State::ALIVE : Card::State::REMOVED
				);
				card.flips -= (card.flips > 0);
			}
		}
		removed += (card.state == Card::State::REMOVED);
	}
	return (removed == card_count);
}
