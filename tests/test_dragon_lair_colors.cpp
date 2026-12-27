// Uebersetzt aus tests/test_dragon_lair_colors.gd
#include "tests/suite.h"

#include "game/ui/c64_palette.h"

namespace ddd {

// Abweichung Nr. 379: die Bilder des Drachenlagers trugen die Farben eines
// VICE-Bildschirmfotos. Massgeblich ist `C64Palette`.
class TestDragonLairColors : public McpTestSuite {
    DDD_CLASS(TestDragonLairColors, McpTestSuite)
public:
    inline static const String ASSET_DIR = "res://assets/locations/dragon_lair/"_s;

    String suite_name() override;
    Ref<Image> _image(String file_name);
    Dictionary _count_colors(Ref<Image> image);
    void test_every_lair_image_uses_the_project_palette();
    void test_dragon_princess_and_rocks_have_the_original_color_indices();
    void test_the_player_token_covers_the_floor();
};

String TestDragonLairColors::suite_name() {
    return "dragon_lair_colors"_s;
}

Ref<Image> TestDragonLairColors::_image(String file_name) {
    Ref<Texture2D> texture =
        cast<Texture2D>(ResourceLoader::load(ASSET_DIR + file_name, "Texture2D"_s, ResourceLoader::CACHE_MODE_IGNORE_DEEP));
    return texture == nullptr ? Ref<Image>(nullptr) : texture->get_image();
}

// Farbindex -> Anzahl der Pixel; -1 zaehlt Farben ausserhalb der Palette.
Dictionary TestDragonLairColors::_count_colors(Ref<Image> image) {
    Dictionary indices;
    for (Int index = 0, index_end = C64Palette::COLORS().size(); index < index_end; ++index) {
        indices.set(C64Palette::COLORS()[index].to_rgba32(), index);
    }
    Dictionary counts;
    for (Int y = 0, y_end = image->get_height(); y < y_end; ++y) {
        for (Int x = 0, x_end = image->get_width(); x < x_end; ++x) {
            Color pixel = image->get_pixel(x, y);
            if (pixel.a == 0.0) {
                continue;
            }
            Int index = indices.get(pixel.to_rgba32(), -1).to<Int>();
            counts.set(index, to_int(counts.get(index, 0)) + 1);
        }
    }
    return counts;
}

void TestDragonLairColors::test_every_lair_image_uses_the_project_palette() {
    TypedArray<String> files = array_of<String>(
        {"dragon_lair_scene_idle.png"_s, "dragon_lair_scene_revisit.png"_s, "dragon_lair_player_token.png"_s,
         "dragon_lair_marker_melee_hit.png"_s, "dragon_lair_marker_physical_hit.png"_s, "dragon_lair_marker_parry.png"_s,
         "dragon_lair_marker_severed_left.png"_s, "dragon_lair_marker_severed_center.png"_s, "dragon_lair_marker_severed_right.png"_s,
         "dragon_lair_flame_frame_0.png"_s, "dragon_lair_flame_frame_1.png"_s, "dragon_lair_flame_frame_2.png"_s});
    for (String file_name : files) {
        Ref<Image> image = _image(file_name);
        assert_true(image != nullptr, file_name);
        if (image != nullptr) {
            assert_eq(to_int(_count_colors(image).get(-1, 0)), 0, "%s: fremde Farben"_s % file_name);
        }
    }
}

// Farbspeicher des Originals: Drache 5, Prinzessin 3, Boden 12, Fels 15.
void TestDragonLairColors::test_dragon_princess_and_rocks_have_the_original_color_indices() {
    Ref<Image> image = _image("dragon_lair_scene_idle.png"_s);
    assert_true(image != nullptr);
    if (image == nullptr) {
        return;
    }
    Dictionary counts = _count_colors(image);
    counts.erase(0);
    Array used = counts.keys();
    used.sort();
    assert_eq(used, array({3, 5, 12, 15}));
}

// Die Figur belegt im Original ihre vier Zeichen ganz, der Boden scheint
// nicht durch.
void TestDragonLairColors::test_the_player_token_covers_the_floor() {
    Ref<Image> image = _image("dragon_lair_player_token.png"_s);
    assert_true(image != nullptr);
    if (image == nullptr) {
        return;
    }
    for (Int y = 0, y_end = image->get_height(); y < y_end; ++y) {
        for (Int x = 0, x_end = image->get_width(); x < x_end; ++x) {
            assert_eq(image->get_pixel(x, y).a, 1.0, "Pixel %d,%d"_s % array({x, y}));
        }
    }
}

static const ClassBinder<TestDragonLairColors> binder_TestDragonLairColors(
    "TestDragonLairColors", "res://tests/test_dragon_lair_colors.gd", [](ClassInfo& c) {
        c.test("test_every_lair_image_uses_the_project_palette", &TestDragonLairColors::test_every_lair_image_uses_the_project_palette);
        c.test(
            "test_dragon_princess_and_rocks_have_the_original_color_indices",
            &TestDragonLairColors::test_dragon_princess_and_rocks_have_the_original_color_indices);
        c.test("test_the_player_token_covers_the_floor", &TestDragonLairColors::test_the_player_token_covers_the_floor);
    });

}  // namespace ddd
