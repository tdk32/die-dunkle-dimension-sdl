shader_type canvas_item;

// Schwarz ist auf dem C64 die Bildschirmfarbe $D021: wechselt sie, leuchtet
// jede schwarze Flaeche mit, auch in Kacheln, Figuren und Schrift.
uniform sampler2D screen_texture : hint_screen_texture, filter_nearest;
uniform vec4 paper : source_color = vec4(0.0, 0.0, 0.0, 1.0);

void fragment() {
	vec4 pixel = textureLod(screen_texture, SCREEN_UV, 0.0);
	if (max(pixel.r, max(pixel.g, pixel.b)) < 0.01) {
		pixel.rgb = paper.rgb;
	}
	COLOR = vec4(pixel.rgb, 1.0);
}
