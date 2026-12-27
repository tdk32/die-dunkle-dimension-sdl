// Mischt die laufenden Stimmen. Das Spiel startet und stoppt sie, das Ausgabegeraet holt sich die Abtastwerte.
#include <algorithm>
#include <map>
#include <mutex>

#include "engine/scene.h"

namespace ddd {

namespace {

struct Voice {
    std::shared_ptr<const AudioStream::Samples> samples;
    double at = 0.0;
    float volume = 1.0f;
};
std::mutex mixer;
std::map<Int, Voice> voices;
Int last_voice = 0;

} // namespace

AudioStreamPlayer::~AudioStreamPlayer() {
    stop();
}

void AudioStreamPlayer::play(double from) {
    stop();
    if (!stream)
        return;
    Voice voice;
    voice.samples = stream->samples();
    if (!voice.samples || voice.samples->frames.empty())
        return;
    voice.at = from * voice.samples->rate;
    voice.volume = float(std::pow(10.0, volume_db / 20.0));
    const std::lock_guard lock(mixer);
    voice_ = ++last_voice;
    voices[voice_] = std::move(voice);
}
void AudioStreamPlayer::stop() {
    const std::lock_guard lock(mixer);
    voices.erase(voice_);
    voice_ = 0;
}
bool AudioStreamPlayer::get_playing() const {
    const std::lock_guard lock(mixer);
    return voices.contains(voice_);
}

void mix_audio(float* frames, std::size_t count, double rate) {
    std::fill_n(frames, count * 2, 0.0f);
    const std::lock_guard lock(mixer);
    for (auto it = voices.begin(); it != voices.end();) {
        Voice& voice = it->second;
        const std::vector<float>& source = voice.samples->frames;
        const double length = double(source.size() / 2), step = voice.samples->rate / rate;
        const bool loops = voice.samples->loop_from < source.size() / 2;
        bool ended = false;
        for (std::size_t i = 0; i < count; ++i) {
            if (voice.at >= length) {
                if (!loops) {
                    ended = true;
                    break;
                }
                voice.at = double(voice.samples->loop_from) + std::fmod(voice.at - length, length - double(voice.samples->loop_from));
            }
            const std::size_t a = std::size_t(voice.at);
            const std::size_t b = a + 1 < source.size() / 2 ? a + 1 : loops ? voice.samples->loop_from : a;
            const float t = float(voice.at - double(a));
            for (std::size_t side = 0; side < 2; ++side)
                frames[i * 2 + side] += (source[a * 2 + side] * (1.0f - t) + source[b * 2 + side] * t) * voice.volume;
            voice.at += step;
        }
        it = ended ? voices.erase(it) : std::next(it);
    }
}

} // namespace ddd
