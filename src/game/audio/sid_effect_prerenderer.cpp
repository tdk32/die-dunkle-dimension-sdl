#include "game/audio/sid_effect_prerenderer.h"

#include "game/audio/sid_effect_renderer.h"

namespace ddd {

SidEffectPrerenderer::SidEffectPrerenderer() {
    _mutex = make<Mutex>();
    _semaphore = make<Semaphore>();
}

bool SidEffectPrerenderer::is_running() {
    return _thread != nullptr;
}

void SidEffectPrerenderer::start() {
    if (_thread != nullptr) {
        return;
    }
    _stop = false;
    _thread = make<Thread>();
    _thread->start(method(this, &SidEffectPrerenderer::_run, "_run"_s));
}

void SidEffectPrerenderer::stop() {
    if (_thread == nullptr) {
        return;
    }
    _mutex->lock();
    _stop = true;
    _queue.clear();
    _mutex->unlock();
    _semaphore->post();
    _thread->wait_to_finish();
    _thread = nullptr;
}

// `sequence` sind die Katalogeintraege der Klangstelle (siehe
// OriginalAudioController._sequence_for()). Sie werden tief kopiert: der
// Thread soll nichts lesen, was der Hauptthread gerade haelt.
void SidEffectPrerenderer::request(String key, Array sequence, Dictionary variables, Int kind) {
    if (_thread == nullptr) {
        return;
    }
    Dictionary job =
        dict({{"key"_s, key}, {"sequence"_s, sequence.duplicate(true)}, {"variables"_s, variables.duplicate(true)}, {"kind"_s, kind}});
    _mutex->lock();
    // Der Vorrat geht vor: er wird im laufenden Kampf gebraucht, der Rest
    // des Katalogs irgendwann.
    if (kind == Kind::VARIANT) {
        _queue.push_front(job);
    } else {
        _queue.append(job);
    }
    _mutex->unlock();
    _semaphore->post();
}

// Fertige Ergebnisse: [{key, kind, result}], in Fertigstellungsreihenfolge.
TypedArray<Dictionary> SidEffectPrerenderer::drain() {
    _mutex->lock();
    TypedArray<Dictionary> done = _inbox.duplicate();
    _inbox.clear();
    _mutex->unlock();
    return done;
}

Int SidEffectPrerenderer::pending_count() {
    _mutex->lock();
    Int count = _queue.size();
    _mutex->unlock();
    return count;
}

void SidEffectPrerenderer::_run() {
    Ref<SidEffectRenderer> renderer = make<SidEffectRenderer>();
    while (true) {
        _semaphore->wait();
        _mutex->lock();
        if (_stop) {
            _mutex->unlock();
            return;
        }
        if (_queue.is_empty()) {
            _mutex->unlock();
            continue;
        }
        Dictionary job = _queue.pop_front();
        _mutex->unlock();
        Ref<SidEffectRenderResult> result = renderer->render_sequence(job["sequence"_s].to<Array>(), job["variables"_s].to<Dictionary>());
        _mutex->lock();
        _inbox.append(dict({{"key"_s, job["key"_s]}, {"kind"_s, job["kind"_s]}, {"result"_s, result}}));
        _mutex->unlock();
        if (finished_handler.is_valid()) {
            finished_handler.call_deferred();
        }
    }
}

static const ClassBinder<SidEffectPrerenderer> binder_SidEffectPrerenderer(
    "SidEffectPrerenderer", "res://scripts/audio/sid_effect_prerenderer.gd",
    [](ClassInfo& c) { c.method("start", &SidEffectPrerenderer::start); });

}  // namespace ddd
