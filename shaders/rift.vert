/* rift.vert
Copyright (c) 2026 by the Boarding Battles fork

Endless Sky is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later version.

Endless Sky is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
this program. If not, see <https://www.gnu.org/licenses/>.
*/

precision highp float;

// Half of the size of the screen.
uniform vec2 scale;
uniform vec2 rift;
uniform float size;
// Only a rift does not need the whole screen.
uniform float part;

in vec2 vert;
out vec2 position;
out vec2 texCoord;

void main() {
	vec2 at = vec2(vert.x, -vert.y);
	position = part == 1. ? rift + at * size * 2. : at * scale;
	gl_Position = vec4(position.x / scale.x, -position.y / scale.y, 0, 1);
	texCoord = gl_Position.xy * .5 + .5;
}
