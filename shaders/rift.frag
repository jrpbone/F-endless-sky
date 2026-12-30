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
// 0: everything. 1 or -1: only what is in front of or behind the rift, to cover the ships that are through.
uniform float part;
// The golden light when it opens and closes. With part 2, this is only that light.
uniform float flash;
uniform float time;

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

void main()
{
	vec2 side = vec2(-forward.y, forward.x);
	vec2 p = position - rift;
	// Across the rift, and along the way.
	float u = dot(p, side) / size;
	float v = dot(p, forward) / size;

	float jag = (noise(vec2(u * 5., time * .7)) - .5) * .13 + (noise(vec2(u * 17., time * 1.9)) - .5) * .05;
	float reach = max(.001, mix(.15, 1.12, min(1., open * 1.6)));
	float ends = 1. - clamp(abs(u) / reach, 0., 1.);
	float half1 = open * .34 * pow(ends, .62);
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
	float d = abs(v + jag * min(1., open * 2.)) - half1;
	float edge = exp(-abs(d) * 26.) * step(.001, ends);
	float isHole = smoothstep(.012, -.012, d) * step(.001, open) * step(.001, ends);

	// Space bends around it.
	vec2 pull = -normalize(p + .001) * exp(-length(vec2(u, v * 1.7)) * 1.6) * open * .030;
	vec3 c = texture(scene, texCoord + vec2(pull.x, -pull.y) * (1. - isHole)).rgb;

	if(part != 0.)
	{
		// Only the side on which the ships are gone, as wide as the rift.
		float gone = step(0., v * part - .02) * step(abs(u), 2.8) * step(abs(v), 4.5) * step(.02, open);
		if(isHole > .5)
			gone = step(0., v * part + .10);
		if(gone < .5)
			discard;
	}

	// Time stands still: a wave runs over the screen and takes the color away.
	float far = length(position) / size;
	float wave = gray * 9. - far;
	float k = clamp(wave * 1.5, 0., 1.) * smoothstep(0., .05, gray);
	float light = dot(c, vec3(.3, .59, .11));
	c = mix(c, vec3(light * .78, light * .82, light * .92), k * .94);
	c += vec3(.35, .5, .8) * exp(-abs(wave) * 5.) * (1. - gray) * step(.001, gray) * .8;

	// What is inside: another place, full of light.
	vec2 q = vec2(u, v * 1.4);
	float r = length(q) + .02;
	float a = atan(q.y, q.x);
	vec2 s = vec2(a * 1.3 + 2.2 / (r + .35) + time * .55, r * 2.6 - time * .9);
	float n = cloud(vec2(cos(s.x), sin(s.x)) * 1.7 + s.y);
	float m = cloud(q * 3.4 + n * 1.8 - time * .4);
	vec3 inside = mix(vec3(.05, .01, .16), vec3(.42, .08, .78), smoothstep(.25, .75, n));
	inside = mix(inside, vec3(.10, .42, 1.), smoothstep(.45, .8, m) * .8);
	inside += vec3(.9, .55, 1.) * pow(max(0., n * m * 2.1), 5.);
	inside += vec3(.7, .85, 1.) * .5 * exp(-r * 5.) * open;
	c = mix(c, inside, isHole);

	// Its burning edge, and lightning along it.
	c += (vec3(.75, .42, 1.) * edge * 1.25 + vec3(1.) * exp(-abs(d) * 120.) * step(.001, ends)) * smoothstep(0., .08, open);
	float bolt = 0.;
	for(int i = 0; i < 4; ++i)
	{
		float f = float(i);
		float on = step(.55, hash(vec2(f * 3.7, floor(time * 9. + f * 2.3))));
		float x0 = (hash(vec2(floor(time * 9. + f * 2.3), f)) - .5) * 1.7;
		float dir = i > 1 ? 1. : -1.;
		float h = (v + jag) * dir - half1;
		float w = x0 + (noise(vec2(h * 9., f * 9. + floor(time * 9. + f * 2.3))) - .5) * .5;
		bolt += on * step(0., h) * exp(-abs(u - w) * 90.) * smoothstep(.75, 0., h) * 1.1;
		bolt += on * step(0., h) * exp(-abs(u - w) * 16.) * smoothstep(.75, 0., h) * .16;
	}
	c += vec3(.72, .66, 1.) * bolt * smoothstep(.25, .8, open);
	// The light that falls out of it.
	c += vec3(1., .62, .16) * exp(-length(vec2(u * .7, v)) * 1.2) * flash * 1.1;
	c += vec3(.30, .16, .62) * exp(-length(vec2(u * .8, v)) * 1.9) * open * .75;

	finalColor = vec4(c * (1. - dark), 1.);
}
