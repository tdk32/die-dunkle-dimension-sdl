// Uebersetzt aus tests/test_intro_colors.gd
#include "tests/suite.h"

#include "game/ui/c64_palette.h"

namespace ddd {

// Abweichung Nr. 380: Titelbilder und Herstellerlogo trugen die grelleren
// Farben der VICE-Bildschirmfotos. Massgeblich ist `C64Palette`.
class TestIntroColors : public McpTestSuite {
    DDD_CLASS(TestIntroColors, McpTestSuite)
public:
    inline static const String IMAGE_ROOT = "res://assets/intro/images"_s;
    static constexpr Int IMAGE_COUNT = 28;

    String suite_name() override;
    TypedArray<String> _collect_images(String directory);
    Int _foreign_pixels(Ref<Image> image, Dictionary allowed);
    void test_every_intro_image_uses_the_project_palette();
};

String TestIntroColors::suite_name() {
    return "intro_colors"_s;
}

TypedArray<String> TestIntroColors::_collect_images(String directory) {
    TypedArray<String> paths;
    for (String file_name : DirAccess::get_files_at(directory)) {
        if (file_name.ends_with(".png"_s)) {
            paths.append(directory.path_join(file_name));
        }
    }
    for (String child : DirAccess::get_directories_at(directory)) {
        paths.append_array(_collect_images(directory.path_join(child)));
    }
    return paths;
}

// Zaehlt deckende Pixel, deren Farbe nicht in der Palette steht.
Int TestIntroColors::_foreign_pixels(Ref<Image> image, Dictionary allowed) {
    image->convert(Image::FORMAT_RGBA8);
    PackedByteArray data = image->get_data();
    Int foreign = 0;
    for (Int offset = 0, offset_end = data.size(); offset < offset_end; offset += 4) {
        if (data[offset + 3] == 0) {
            continue;
        }
        if (!allowed.has(Vector3i(data[offset], data[offset + 1], data[offset + 2]))) {
            foreign += 1;
        }
    }
    return foreign;
}

void TestIntroColors::test_every_intro_image_uses_the_project_palette() {
    Dictionary allowed;
    for (Color color : C64Palette::COLORS()) {
        allowed.set(Vector3i(color.get_r8(), color.get_g8(), color.get_b8()), true);
    }
    TypedArray<String> paths = _collect_images(IMAGE_ROOT);
    assert_eq(paths.size(), IMAGE_COUNT, "Anzahl der Intro-Bilder"_s);
    for (String path : paths) {
        Ref<Image> image = make<Image>();
        assert_eq(image->load(ProjectSettings::globalize_path(path)), OK, path);
        assert_eq(_foreign_pixels(image, allowed), 0, "%s: fremde Farben"_s % path);
    }
}

static const ClassBinder<TestIntroColors> binder_TestIntroColors("TestIntroColors", "res://tests/test_intro_colors.gd", [](ClassInfo& c) {
    c.test("test_every_intro_image_uses_the_project_palette", &TestIntroColors::test_every_intro_image_uses_the_project_palette);
});

}  // namespace ddd
