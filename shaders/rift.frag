/* rift.frag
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

uniform sampler2D scene;
// Where the rift is, in pixels from the middle of the screen, and the direction in which one flies through it.
uniform vec2 rift;
uniform vec2 forward;
uniform float size;
uniform float open;
uniform float gray;
uniform float dark;
// 0: the picture of everything that stands still. 1: one rift. 2: the golden light over everything.
uniform float part;
// The golden light when it opens and closes.
uniform float flash;
uniform float time;
// No two rifts are the same.
uniform float seed;

in vec2 position;
in vec2 texCoord;
out vec4 finalColor;

float hash(vec2 p)
{
	p = fract(p * vec2(123.34, 345.45));
	p += dot(p, p + 34.345);
	return fract(p.x * p.y);
}

float noise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3. - 2. * f);
	return mix(mix(hash(i), hash(i + vec2(1., 0.)), f.x), mix(hash(i + vec2(0., 1.)), hash(i + vec2(1., 1.)), f.x), f.y);
}

float cloud(vec2 p)
{
	float v = 0.;
	float a = .5;
	for(int i = 0; i < 4; ++i)
	{
		v += a * noise(p);
		p = mat2(1.6, 1.2, -1.2, 1.6) * p + 3.1;
		a *= .5;
	}
	return v;
}

// Something looks out of the smoke, but one can never be sure.
float face(vec2 p, float t)
{
	p += (vec2(noise(p * 3. + t), noise(p * 3. - t + 9.)) - .5) * .30;
	float head = smoothstep(.60, .30, length(p * vec2(1.25, .92)));
	float eyes = smoothstep(.15, .05, length((vec2(abs(p.x), p.y) - vec2(.17, -.10)) * vec2(1., 1.45)));
	float mouth = smoothstep(.16, .05, length((p - vec2(0., .24)) * vec2(1.1, .75 + .25 * sin(t * 2.))));
	return head * (1. - max(eyes, mouth) * 1.35);
}

void main()
{
	if(part < .5)
	{
		// Time stands still: a wave runs over the screen and takes the color away.
		vec3 c = texture(scene, texCoord).rgb;
		float far = length(position) / size;
		float wave = gray * 9. - far;
		float k = clamp(wave * 1.5, 0., 1.) * smoothstep(0., .05, gray);
		float light = dot(c, vec3(.3, .59, .11));
		c = mix(c, vec3(light * .78, light * .82, light * .92), k * .94);
		c += vec3(.35, .5, .8) * exp(-abs(wave) * 5.) * (1. - gray) * step(.001, gray) * .8;
		finalColor = vec4(c * (1. - dark), 1.);
		return;
	}
	vec2 p = position - rift;
	if(part > 1.5)
	{
		// White in the middle, then yellow, orange and a dark red, as it fades.
		float away = length(p) / size;
		float g = clamp(flash * 1.18 - away * (.13 + .12 * (1. - flash)), 0., 1.) * smoothstep(0., .25, flash);
		vec3 gold = mix(vec3(.26, .02, 0.), vec3(1., .36, .04), smoothstep(0., .5, g));
		gold = mix(gold, vec3(1., .80, .22), smoothstep(.40, .78, g));
		gold = mix(gold, vec3(1., .98, .80), smoothstep(.74, 1., g));
		float cover = pow(g, .8);
		finalColor = vec4(gold * cover * .92, cover * .80) * (1. - dark);
		return;
	}
	vec2 side = vec2(-forward.y, forward.x);
	// Across the rift, and along the way.
	float u = dot(p, side) / size;
	float v = dot(p, forward) / size;

	// Torn open, not cut: ragged on both sides, with cracks that run into space.
	float up = v < 0. ? 0. : 17.;
	float jag = (noise(vec2(u * 5. + seed, time * .7)) - .5) * .13;
	float rag = (noise(vec2(u * 11. + seed + up, time * 1.1)) - .5) * .15 + (noise(vec2(u * 31. + seed + up, time * 2.3)) - .5) * .06;
	float cell = u * 4.5 + seed * 3. + up;
	float crack = pow(1. - abs(noise(vec2(cell, floor(time * 4.) * .23)) * 2. - 1.), 7.) * .26 * step(.45, hash(vec2(floor(cell), up + seed)));
	float reach = max(.001, mix(.15, 1.12, min(1., open * 1.6)));
	float ends = 1. - clamp(abs(u) / reach, 0., 1.);
	float half1 = open * (.32 * pow(ends, .62) + (rag + crack) * smoothstep(0., .25, ends));
	float d = abs(v + jag * min(1., open * 2.)) - half1;
	float isIn = step(.001, ends);
	float edge = exp(-abs(d) * 24.) * isIn;
	float isHole = smoothstep(.012, -.012, d) * isIn;

	// What is inside: a place that never stays the same.
	vec2 q = vec2(u, v * 1.4);
	float r = length(q) + .02;
	float a = atan(q.y, q.x);
	float t = time + seed;
	vec2 s = vec2(a * 1.3 + 2.2 / (r + .35) + t * .55, r * 2.6 - t * .9);
	float n = cloud(vec2(cos(s.x), sin(s.x)) * 1.7 + s.y);
	float m = cloud(q * 3.4 + n * 1.8 - t * .4);
	float drift = noise(q * 1.7 + vec2(t * .31, -t * .23));
	float sick = smoothstep(.62, .85, noise(q * 2.3 + vec2(-t * .27, t * .19) + 40.));
	vec3 inside = mix(vec3(.05, .01, .14), mix(vec3(.40, .07, .80), vec3(.80, .06, .52), smoothstep(.40, .75, drift)), smoothstep(.25, .75, n));
	inside = mix(inside, vec3(.08, .30, .95), smoothstep(.45, .8, m) * .75);
	inside = mix(inside, vec3(.26, .66, .20) * (.35 + n), sick * smoothstep(.35, .7, m + n * .3) * .75);
	inside += vec3(.9, .55, 1.) * pow(max(0., n * m * 2.1), 5.);
	// The shapes come and go.
	float turn = t * .42;
	float who = floor(turn);
	vec2 at = vec2((hash(vec2(who, 3.1)) - .5) * .9, 0.);
	float seen = sin(fract(turn) * 3.1416);
	float f = face((vec2(u, v * 1.15) - at) / .44, t * .6);
	inside = mix(inside, inside * .25 + vec3(.62, .50, .85) * f * (.35 + .65 * n), seen * seen * .62 * smoothstep(.62, .40, length((vec2(u, v) - at) / .44)));
	inside += vec3(.7, .85, 1.) * .35 * exp(-r * 6.) * open;

	vec3 c = inside * isHole;
	float cover = isHole;
	// Threads of space still hold it together.
	float thread = exp(-abs(noise(vec2(u * 6. + v * 3. + seed, 5.)) - .5) * 90.) * smoothstep(-.16, -.02, d) * isHole;
	c += vec3(.55, .35, .8) * thread * .8;

	// Its burning edge, and lightning along it.
	float glow = smoothstep(0., .08, open);
	c += (vec3(.80, .36, 1.) * edge * 1.2 + vec3(1., .92, 1.) * exp(-abs(d) * 110.) * isIn) * glow;
	float bolt = 0.;
	for(int i = 0; i < 4; ++i)
	{
		float k = float(i) + seed;
		float on = step(.55, hash(vec2(k * 3.7, floor(time * 9. + k * 2.3))));
		float x0 = (hash(vec2(floor(time * 9. + k * 2.3), k)) - .5) * 1.7;
		float dir = i > 1 ? 1. : -1.;
		float h = (v + jag) * dir - half1;
		float w = x0 + (noise(vec2(h * 9., k * 9. + floor(time * 9. + k * 2.3))) - .5) * .5;
		bolt += on * step(0., h) * exp(-abs(u - w) * 90.) * smoothstep(.75, 0., h) * 1.1;
		bolt += on * step(0., h) * exp(-abs(u - w) * 16.) * smoothstep(.75, 0., h) * .16;
	}
	c += vec3(.72, .66, 1.) * bolt * smoothstep(.25, .8, open);
	// The light that falls out of it, and the golden burst when it opens.
	// It ends before the edge of what is drawn.
	float fade = smoothstep(1.95, .55, length(vec2(u, v)));
	vec3 shine = vec3(0.);
	shine += vec3(.30, .16, .62) * exp(-length(vec2(u * .8, v)) * 1.9) * open * .75;
	shine += vec3(1., .58, .14) * exp(-length(vec2(u * .8, v)) * 1.7) * flash * 1.5;
	shine += vec3(1., .85, .45) * exp(-length(vec2(u * .8, v)) * 5.) * flash * 1.3;
	finalColor = vec4(c * smoothstep(1.95, 1.6, max(abs(u), abs(v))) + shine * fade, cover) * (1. - dark);
}
