// Fenster, Tonausgabe und Hauptschleife.
#pragma once

struct SDL_AudioStream;
struct SDL_Renderer;
struct SDL_Texture;
struct SDL_Window;
union SDL_Event;

namespace ddd {

class App {
public:
    ~App();
    bool open();
    // Laeuft, bis das Spiel endet; liefert den Rueckgabewert des Programms.
    int run();

private:
    void open_audio();
    void handle_events();
    void present();
    static bool redraw_exposed(void* app, SDL_Event* event);
    void set_mode(long long mode);

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* texture_ = nullptr;
    SDL_AudioStream* audio_ = nullptr;
};

// Meldet einen Fehler, der den Start verhindert.
void show_start_error(const char* text);

} // namespace ddd
