// Dienste des Systems: Dateien, Zeit, Einstellungen, JSON, Zufall, Nebenlaeufigkeit, Eingabezustand.
#pragma once

#include <condition_variable>
#include <cstdio>
#include <thread>

#include "engine/keys.h"
#include "engine/object.h"

namespace ddd {

class Node;
class SceneTree;
class InputEvent;

struct Engine {
    inline static double time_scale = 1.0;
    inline static Int max_fps = 0;
    static Ref<SceneTree> get_main_loop();
    static bool is_editor_hint() { return false; }
};

struct Time {
    static Int get_ticks_msec();
    static Int get_ticks_usec();
    // Vorgegebene Zeit in Mikrosekunden fuer wiederholbare Ablaeufe; negativ = echte Uhr.
    inline static Int fixed_usec = -1;
    static String get_datetime_string_from_system(bool utc = false, bool use_space = false);
};

struct OS {
    static String get_environment(const String& name);
    static String get_user_data_dir();
    static String choose_user_dir();
    static String get_keycode_string(Int code);
    static Int find_keycode_from_string(const String& name);
    static PackedStringArray get_cmdline_user_args() { return arguments; }
    static void delay_msec(Int milliseconds);
    static Int execute(const String& program, const PackedStringArray& arguments, const Array& output = Array(), bool read_stderr = false,
        bool open_console = false);
    inline static PackedStringArray arguments;
};

struct ProjectSettings {
    static Variant get_setting(const String& name, const Variant& otherwise = Variant());
    static void set_setting(const String& name, const Variant& value);
    static bool has_setting(const String& name);
    static void clear(const String& name);
    // `res://` und `user://` in Pfade des Systems uebersetzen.
    static String globalize_path(const String& path);
};

struct DisplayServer {
    enum : Int { WINDOW_MODE_WINDOWED = 0, WINDOW_MODE_MINIMIZED = 1, WINDOW_MODE_MAXIMIZED = 2, WINDOW_MODE_FULLSCREEN = 3, WINDOW_MODE_EXCLUSIVE_FULLSCREEN = 4 };
    static String get_name() { return String(headless ? "headless" : "sdl"); }
    static Int window_get_mode() { return mode; }
    static void window_set_mode(Int wanted);

    inline static bool headless = true;
    inline static Int mode = WINDOW_MODE_WINDOWED;
    // Meldet dem Fenster einen neuen Zustand.
    inline static std::function<void(Int)> on_mode;
};

struct Input {
    static bool is_key_pressed(Int keycode);
    static void parse_input_event(const Ref<InputEvent>& event);
    static void set_key_pressed(Int keycode, bool pressed);
    static void release_all();
};

class FileAccess : public RefCounted {
    DDD_CLASS(FileAccess, RefCounted)
public:
    enum : Int { READ = 1, WRITE = 2, READ_WRITE = 3 };
    ~FileAccess() override { close(); }

    static Ref<FileAccess> open(const String& path, Int mode);
    static bool file_exists(const String& path);
    static String get_file_as_string(const String& path);
    static PackedByteArray get_file_as_bytes(const String& path);
    static Int get_modified_time(const String& path);
    static String get_sha256(const String& path);
    static Int get_open_error() { return open_error; }

    String get_as_text() const;
    PackedByteArray get_buffer(Int length);
    Int get_length() const { return Int(content_.size()); }
    Int get_position() const { return position_; }
    void store_string(const String& text);
    void flush();
    void close();

private:
    inline static thread_local Int open_error = 0;
    std::string path_;
    std::string content_;
    Int position_ = 0;
    bool writing_ = false;
};

class DirAccess : public RefCounted {
    DDD_CLASS(DirAccess, RefCounted)
public:
    static Ref<DirAccess> open(const String& path);
    static bool dir_exists_absolute(const String& path);
    static Int make_dir_recursive_absolute(const String& path);
    static Int remove_absolute(const String& path);
    static Int rename_absolute(const String& from, const String& to);
    static PackedStringArray get_files_at(const String& path);
    static PackedStringArray get_directories_at(const String& path);

    void list_dir_begin();
    String get_next();
    bool current_is_dir() const { return current_is_directory_; }
    void list_dir_end();
    PackedStringArray get_files() const;
    PackedStringArray get_directories() const;

private:
    std::vector<std::pair<String, bool>> entries_;
    std::size_t next_ = 0;
    bool current_is_directory_ = false;
};

// Liest Einstellungsdateien im Aufbau von `project.godot`.
class ConfigFile : public RefCounted {
    DDD_CLASS(ConfigFile, RefCounted)
public:
    Int load(const String& path);
    Variant get_value(const String& section, const String& key, const Variant& otherwise = Variant()) const;

private:
    Dictionary values_;
};

class JSON : public RefCounted {
    DDD_CLASS(JSON, RefCounted)
public:
    Int parse(const String& text);
    Variant get_data() const { return data_; }
    Int get_error_line() const { return line_; }
    String get_error_message() const { return message_; }
    static Variant parse_string(const String& text);
    static String stringify(const Variant& value, const String& indent = String(), bool sort_keys = true, bool full_precision = false);

private:
    Variant data_;
    Int line_ = 0;
    String message_;
};

class HashingContext : public RefCounted {
    DDD_CLASS(HashingContext, RefCounted)
public:
    enum : Int { HASH_SHA256 = 2 };
    HashingContext();
    ~HashingContext() override;
    Int start(Int type);
    Int update(const PackedByteArray& bytes);
    PackedByteArray finish();

private:
    std::unique_ptr<class Sha256> hash_;
};

class RegExMatch : public RefCounted {
    DDD_CLASS(RegExMatch, RefCounted)
public:
    String get_string(Int group = 0) const { return group < groups.size() ? groups[group] : String(); }
    PackedStringArray groups;
};

class RegEx : public RefCounted {
    DDD_CLASS(RegEx, RefCounted)
public:
    static Ref<RegEx> create_from_string(const String& pattern);
    Int compile(const String& pattern);
    TypedArray<Ref<RegExMatch>> search_all(const String& text) const;
    String sub(const String& text, const String& replacement, bool all = false) const;

private:
    std::string pattern_;
};

// Zufallszahlen nach dem Verfahren von Godot (PCG32): gleicher Startwert, gleiche Folge.
class RandomNumberGenerator : public RefCounted {
    DDD_CLASS(RandomNumberGenerator, RefCounted)
public:
    RandomNumberGenerator() { randomize(); }
    void set_seed(Int seed);
    Int get_seed() const { return Int(seed_); }
    void randomize();
    // Ab 0: jede neue Zufallsquelle bekommt die naechste Zahl als Anfang (wiederholbare Ablaeufe).
    inline static Int fixed_seed = -1;
    Int randi() { return next(); }
    double randf();
    Int randi_range(Int from, Int to);
    double randf_range(double from, double to) { return float(randf()) * (float(to) - float(from)) + float(from); }

private:
    std::uint32_t next();
    std::uint64_t state_ = 0, increment_ = 0, seed_ = 0;
};
RandomNumberGenerator& global_random();
// Die freie Funktion rechnet anders als die Methode, wie in Godot.
inline double randf() { return float(global_random().randi()) / float(0xFFFFFFFFu); }
inline Int randi() { return global_random().randi(); }
inline Int randi_range(Int from, Int to) { return global_random().randi_range(from, to); }
inline void randomize() { global_random().randomize(); }
inline void seed(Int value) { global_random().set_seed(value); }

class Thread : public RefCounted {
    DDD_CLASS(Thread, RefCounted)
public:
    ~Thread() override;
    Int start(const Callable& work, Int priority = 1);
    Variant wait_to_finish();

private:
    std::thread thread_;
    Variant result_;
};
class Mutex : public RefCounted {
    DDD_CLASS(Mutex, RefCounted)
public:
    void lock() { mutex_.lock(); }
    void unlock() { mutex_.unlock(); }

private:
    std::recursive_mutex mutex_;
};
class Semaphore : public RefCounted {
    DDD_CLASS(Semaphore, RefCounted)
public:
    void wait();
    void post(Int count = 1);

private:
    std::mutex mutex_;
    std::condition_variable changed_;
    Int count_ = 0;
};
struct WorkerThreadPool {
    static Int add_task(const Callable& work, bool high_priority = false, const String& description = String());
    static Int wait_for_task_completion(Int task);
};

} // namespace ddd
