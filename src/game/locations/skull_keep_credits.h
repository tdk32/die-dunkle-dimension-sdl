// Uebersetzt aus scripts/locations/skull_keep_credits.gd
#pragma once

#include "engine/engine.h"

namespace ddd {

class LocationDialogueStep;

// Laedt den Abspann der Schaedelfeste aus den extrahierten Daten und gibt ihn
// als Folge von LocationDialogueStep aus.
//
// Die Daten stammen aus ddd.twnq.prg Z. 5010-5256, extrahiert von
// tools/extract_skull_keep_credits.py; Herleitung in
// docs/skull_keep_analysis.md Abschnitt 10. Hier wird nichts mehr abgeleitet,
// nur uebersetzt -- der Abspann steht vollstaendig in der JSON.
class SkullKeepCredits : public RefCounted {
    DDD_CLASS(SkullKeepCredits, RefCounted)
public:
    inline static const String DATA_PATH = "res://data/skull_keep/skull_keep_credits.json"_s;
    // Rollenname aus der JSON -> LocationDialogueStep.Role.
    static const Dictionary& ROLE_BY_NAME();

    // Bild-ID -> Dictionary mit Textur, Spalten/Zeilen und Bildschirmposition.
    Dictionary pictures;
    // Der Sturz ins Nichts (`twnq` Z. 5220-5232, Abweichung Nr. 248): Farbtabelle,
    // Startzeiger, Feldmasse, die vier Figurphasen als Textur und die sechs
    // Stufen. Leer, wenn die Daten fehlen.
    Dictionary fall_into_nothing;
    // Die geladene Schrittfolge.
    TypedArray<Ref<LocationDialogueStep>> steps;

    void _init(String data_path = DATA_PATH);
    bool is_loaded();
    TypedArray<Ref<LocationDialogueStep>> build_steps();
    Dictionary picture(String picture_id);
    void _load(String data_path);
    void _load_pictures(Array entries);
    void _load_fall(Dictionary record);
    Array fall_stages();
    Array fall_colour_table();
    void _load_steps(Array sequence);
};

}  // namespace ddd
