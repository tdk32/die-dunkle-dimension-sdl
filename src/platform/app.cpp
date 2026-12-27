#include "platform/app.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <vector>

#include "engine/files.h"
#include "platform/keyboard.h"

namespace ddd {

namespace {

constexpr const char* TITLE = "Die Dunkle Dimension";
constexpr int AUDIO_RATE = 44100;
// Nach einem Haenger (Fenster verschoben, Rechner geweckt) soll die Spielzeit nicht springen.
constexpr double LONGEST_FRAME = 0.25;

void feed_audio(void*, SDL_AudioStream* stream, int wanted, int) {
    static std::vector<float> buffer;
    const std::size_t frames = std::size_t(wanted) / (2 * sizeof(float));
    if (frames == 0)
        return;
    buffer.resize(frames * 2);
    mix_audio(buffer.data(), frames, AUDIO_RATE);
    SDL_PutAudioStreamData(stream, buffer.data(), int(buffer.size() * sizeof(float)));
}

} // namespace

void show_start_error(const char* text) {
    SDL_Log("%s", text);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, text, nullptr);
}

App::~App() {
    SDL_RemoveEventWatch(redraw_exposed, this);
    DisplayServer::on_mode = nullptr;
    SDL_DestroyAudioStream(audio_);
    SDL_DestroyTexture(texture_);
    SDL_DestroyRenderer(renderer_);
    SDL_DestroyWindow(window_);
    SDL_Quit();
}

bool App::open() {
    SDL_SetAppMetadata(TITLE, "1.0.0", nullptr);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        show_start_error(SDL_GetError());
        return false;
    }
    const auto setting = [](const char* name) { return int(convert<Int>(ProjectSettings::get_setting(String(name)))); };
    const int width = setting("display/window/size/viewport_width"), height = setting("display/window/size/viewport_height");
    if (!SDL_CreateWindowAndRenderer(TITLE, setting("display/window/size/window_width_override"), setting("display/window/size/window_height_override"),
            SDL_WINDOW_RESIZABLE, &window_, &renderer_)) {
        show_start_error(SDL_GetError());
        return false;
    }
    SDL_SetRenderVSync(renderer_, 1);
    // Ganzzahlige Vergroesserung: jeder C64-Bildpunkt bleibt gleich breit, der Rest des Schirms schwarz
    SDL_SetRenderLogicalPresentation(renderer_, width, height, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    texture_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!texture_) {
        show_start_error(SDL_GetError());
        return false;
    }
    SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST);
    const std::string picture = files::read("res://icon.png"_s).value_or("");
    if (SDL_Surface* icon = SDL_LoadPNG_IO(SDL_IOFromConstMem(picture.data(), picture.size()), true)) {
        SDL_SetWindowIcon(window_, icon);
        SDL_DestroySurface(icon);
    }
    DisplayServer::headless = false;
    DisplayServer::on_mode = [this](Int mode) { set_mode(mode); };
    // Waehrend das Fenster gezogen wird, haelt Windows die Hauptschleife an; gezeichnet wird trotzdem
    SDL_AddEventWatch(redraw_exposed, this);
    open_audio();
    return true;
}

// Ohne Tonausgabe laeuft das Spiel stumm weiter.
void App::open_audio() {
    const SDL_AudioSpec format{SDL_AUDIO_F32, 2, AUDIO_RATE};
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        audio_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format, feed_audio, nullptr);
    if (audio_)
        SDL_ResumeAudioStreamDevice(audio_);
    else
        SDL_Log("Keine Tonausgabe: %s", SDL_GetError());
}

void App::set_mode(long long mode) {
    const bool full = mode == DisplayServer::WINDOW_MODE_FULLSCREEN || mode == DisplayServer::WINDOW_MODE_EXCLUSIVE_FULLSCREEN;
    SDL_SetWindowFullscreen(window_, full);
    full ? SDL_HideCursor() : SDL_ShowCursor();
}

void App::handle_events() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_EVENT_QUIT:
                main_tree()->quit();
                break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                Input::release_all();
                break;
            case SDL_EVENT_KEY_DOWN:
            case SDL_EVENT_KEY_UP:
                Input::parse_input_event(key_event_from(event.key));
                break;
            default:
                break;
        }
    }
}

bool App::redraw_exposed(void* app, SDL_Event* event) {
    if (event->type == SDL_EVENT_WINDOW_EXPOSED && SDL_IsMainThread())
        static_cast<App*>(app)->present();
    return true;
}

void App::present() {
    const Ref<Image> picture = main_tree()->root->render();
    SDL_UpdateTexture(texture_, nullptr, picture->pixels(), int(picture->get_width() * 4));
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    SDL_RenderTexture(renderer_, texture_, nullptr, nullptr);
    SDL_RenderPresent(renderer_);
}

int App::run() {
    const Ref<SceneTree> tree = main_tree();
    Uint64 last = SDL_GetTicksNS();
    while (!tree->quitting) {
        handle_events();
        const Uint64 now = SDL_GetTicksNS();
        tree->advance(std::min(double(now - last) / 1e9, LONGEST_FRAME));
        last = now;
        const bool unseen = SDL_GetWindowFlags(window_) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED | SDL_WINDOW_HIDDEN);
        if (!unseen)
            present();
        // Ohne wirksame Bildsynchronisation nicht durchdrehen; ungesehen genuegen 60 Bilder
        const Uint64 shortest = unseen ? 16'000'000 : 4'000'000;
        if (const Uint64 spent = SDL_GetTicksNS() - now; spent < shortest)
            SDL_DelayNS(shortest - spent);
    }
    return int(tree->exit_code);
}

} // namespace ddd
