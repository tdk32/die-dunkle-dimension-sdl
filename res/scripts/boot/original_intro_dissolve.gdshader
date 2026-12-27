shader_type canvas_item;

// Zeigt ein Bild Punkt fuer Punkt in der Reihenfolge von `step_order`
// (siehe OriginalIntroDissolve).
uniform sampler2D step_order : filter_nearest;
uniform float progress = 0.0;
uniform bool leaving = false;
uniform bool dark = false;
uniform vec4 empty_color = vec4(0.0, 0.0, 0.0, 1.0);

void fragment() {
	bool reached = texture(step_order, UV).r < progress;
	if (dark) {
		COLOR = vec4(0.0, 0.0, 0.0, 1.0);
	} else if (reached == leaving) {
		COLOR = empty_color;
	}
}
