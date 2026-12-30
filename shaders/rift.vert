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

in vec2 vert;
out vec2 position;
out vec2 texCoord;

void main() {
	position = vec2(vert.x, -vert.y) * scale;
	texCoord = vert * .5 + .5;
	gl_Position = vec4(vert, 0, 1);
}
