#include "world.hpp"

namespace {

constexpr int BOMB_ITEMS = 4; // the other slots are for points
constexpr int FLOOR = (PLAYFIELD_BOTTOM - Item::SIZE);
constexpr int REACH = 24;
constexpr int SPLASH_RADIUS_END = 48;
constexpr int TEXT_FRAMES = 16;
constexpr int BOMB_POINTS = 10000; // when no more fit
constexpr int POINT_VALUE_MAX = 65530;

}

void World::items_add(Item::Type type, int left, int top) {
	const bool bomb_item = (type == Item::Type::BOMB);
	const int end = (bomb_item ? BOMB_ITEMS : int(sizeof(items) / sizeof(items[0])));
	for (int i = (bomb_item ? 0 : BOMB_ITEMS); i < end; i++) {
		if (items[i].state == Item::State::FREE) {
			items[i] = {
				Item::State::SPLASH, type, 4, 0, int16_t(left), int16_t(top), 2, 0
			};
			return;
		}
	}
}

void World::item_collect(Item &item) {
	item.state = Item::State::COLLECTED;
	item.velocity_y = -2;
	item.frames = TEXT_FRAMES;
	item.top = ((item.top > FLOOR) ? FLOOR : item.top);
	item.points = 0;
	if (item.type == Item::Type::POINT) {
		int32_t &value = progress.point_value;
		if (value < 59999) {
			value += ((value < 10000) ? 1000 : 10000);
		}
		if (value >= 60000) {
			value = POINT_VALUE_MAX;
		}
		item.points = value;
	} else if (progress.bombs < Progress::BOMBS_MAX) {
		progress.bombs++;
	} else {
		item.points = BOMB_POINTS;
	}
	progress.score += item.points;
	play_sound(SOUND_ITEM);
}

void World::items_update() {
	for (auto &item : items) {
		const int x = (item.left - player.left);
		if (
			((item.state == Item::State::FALL) || (item.state == Item::State::BOUNCE)) &&
			(x > -REACH) && (x < REACH) && (item.top > (Player::TOP - REACH))
		) {
			item_collect(item);
		}
		switch (item.state) {
		case Item::State::FREE:
			break;
		case Item::State::SPLASH:
			item.radius += 4;
			if (item.radius >= SPLASH_RADIUS_END) {
				item.state = Item::State::FALL;
			}
			break;
		case Item::State::FALL:
			item.top += item.velocity_y;
			if (item.top < FLOOR) {
				break;
			}
			item.velocity_y = -8;
			item.state = Item::State::BOUNCE;
			[[fallthrough]];
		case Item::State::BOUNCE:
			item.top += item.velocity_y++;
			if (item.top >= PLAYFIELD_BOTTOM) {
				item.state = Item::State::FREE;
				if (item.type == Item::Type::POINT) {
					progress.point_value = 0;
				}
			}
			break;
		case Item::State::COLLECTED:
			item.top += item.velocity_y;
			if (--item.frames == 0) {
				item.state = Item::State::FREE;
			}
			break;
		}
	}
}

void World::items_clear() {
	for (auto &item : items) {
		item = {};
	}
}
