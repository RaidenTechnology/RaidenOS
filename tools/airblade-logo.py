#!/usr/bin/env python3
# AirBlade logosunu uretir: docs/airblade/logo.svg ve panonun gomdugu
# user/rt/airblade_logo.hpp (bosluklari atilmis ayni SVG).
#     python tools/airblade-logo.py
import os
import re

def hilal(cx, cy, rx, ry, kalin, aci, on, dolgu, opak):
    x1, x2 = cx - rx, cx + rx
    if on:
        d = 'M%g,%g A%g,%g 0 0 1 %g,%g A%g,%g 0 0 0 %g,%g Z' % (x2, cy, rx, ry, x1, cy, rx, ry - kalin, x2, cy)
    else:
        d = 'M%g,%g A%g,%g 0 0 1 %g,%g A%g,%g 0 0 0 %g,%g Z' % (x1, cy, rx, ry, x2, cy, rx, ry - kalin, x1, cy)
    return '<path d="%s" fill="%s" opacity="%g" transform="rotate(%g %g %g)"/>' % (d, dolgu, opak, aci, cx, cy)

HELIS = [(150, 62, 18, 6, 0.9), (214, 88, 24, 8, 1.0), (282, 118, 30, 10, 1.0)]
arka = '\n    '.join(hilal(256, cy, rx, ry, k, -14, False, 'url(#ruzgar_arka)', 0.55 * o) for cy, rx, ry, k, o in HELIS)
on = '\n    '.join(hilal(256, cy, rx, ry, k, -14, True, 'url(#ruzgar_on)', o) for cy, rx, ry, k, o in HELIS)

RUNLER = [
    'M256,122 v26 M256,127 l6,6 M256,137 l6,6',
    'M256,160 v26 M250,165 l6,8 l6,-8',
    'M256,198 v26 M251,203 l10,10 M261,203 l-10,10',
    'M256,236 v26 M256,245 l6,-7 M256,245 l-6,-7',
    'M256,274 v26 M250,285 h12 M250,294 l6,-5 l6,5',
]
runler = '\n      '.join('<path d="%s"/>' % r for r in RUNLER)

svg = f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="512" height="512">
  <defs>
    <radialGradient id="zemin" cx="50%" cy="42%" r="72%">
      <stop offset="0" stop-color="#241f40"/>
      <stop offset="1" stop-color="#0a0913"/>
    </radialGradient>
    <linearGradient id="ruzgar_on" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="#5ff2ff" stop-opacity="0.05"/>
      <stop offset="0.55" stop-color="#7ff5ff" stop-opacity="0.9"/>
      <stop offset="1" stop-color="#f2feff"/>
    </linearGradient>
    <linearGradient id="ruzgar_arka" x1="1" y1="0" x2="0" y2="0">
      <stop offset="0" stop-color="#5ff2ff" stop-opacity="0.05"/>
      <stop offset="1" stop-color="#5ff2ff" stop-opacity="0.8"/>
    </linearGradient>
    <linearGradient id="siper" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#ff4d66"/>
      <stop offset="1" stop-color="#a3122c"/>
    </linearGradient>
    <filter id="isilti" x="-60%" y="-60%" width="220%" height="220%">
      <feGaussianBlur stdDeviation="1.3" result="b"/>
      <feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge>
    </filter>
    <filter id="hale" x="-50%" y="-50%" width="200%" height="200%">
      <feGaussianBlur stdDeviation="7"/>
    </filter>
  </defs>

  <rect width="512" height="512" rx="104" fill="url(#zemin)"/>
  <circle cx="256" cy="256" r="208" fill="none" stroke="#ff2d4b" stroke-opacity="0.18" stroke-width="2"/>
  <circle cx="256" cy="256" r="192" fill="none" stroke="#5ff2ff" stroke-opacity="0.10" stroke-width="1.5" stroke-dasharray="3 9"/>

  <g transform="rotate(38 256 256)">
    {arka}

    <path d="M256,36 L284,100 L284,318 L228,318 L228,100 Z" fill="#5ff2ff" opacity="0.22" filter="url(#hale)"/>
    <path d="M256,42 L234,100 L234,318 L256,318 Z" fill="#e6eefa"/>
    <path d="M256,42 L278,100 L278,318 L256,318 Z" fill="#8699ba"/>
    <path d="M256,42 L234,100 L237,100 L256,49 Z" fill="#ffffff"/>
    <rect x="248" y="112" width="16" height="198" rx="8" fill="#17162a"/>
    <g fill="none" stroke="#ff3550" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round" filter="url(#isilti)">
      {runler}
    </g>

    <path d="M172,322 C200,309 232,315 256,317 C280,315 312,309 340,322 C350,327 350,339 340,341 C320,336 288,338 256,342 C224,338 192,336 172,341 C162,339 162,327 172,322 Z" fill="url(#siper)"/>
    <path d="M172,331 c-17,-3 -24,-20 -10,-26 c10,-4 16,5 9,10" fill="none" stroke="#ff4d66" stroke-width="3.2" stroke-linecap="round"/>
    <path d="M340,331 c17,-3 24,-20 10,-26 c-10,-4 -16,5 -9,10" fill="none" stroke="#ff4d66" stroke-width="3.2" stroke-linecap="round"/>
    <rect x="246" y="342" width="20" height="80" rx="4" fill="#2a2742"/>
    <g stroke="#57527e" stroke-width="2.6" stroke-linecap="round">
      <path d="M246,354 l20,-7 M246,366 l20,-7 M246,378 l20,-7 M246,390 l20,-7 M246,402 l20,-7 M246,414 l20,-7"/>
    </g>
    <path d="M256,421 L272,437 L256,457 L240,437 Z" fill="url(#siper)"/>
    <circle cx="256" cy="438" r="4.2" fill="#ffd6dc" filter="url(#isilti)"/>

    {on}
    <g fill="none" stroke="#9ff7ff" stroke-linecap="round" opacity="0.5">
      <path d="M380,232 C410,226 430,230 452,222" stroke-width="2"/>
      <path d="M392,312 C418,310 436,316 456,310" stroke-width="1.8"/>
      <path d="M84,214 C108,206 124,210 140,204" stroke-width="1.6"/>
    </g>
  </g>
</svg>
'''

kok = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
open(os.path.join(kok, 'docs', 'airblade', 'logo.svg'), 'w', encoding='utf-8', newline='\n').write(svg)
ince = re.sub(r'>\s+<', '><', svg.strip())
ince = re.sub(r'\s+', ' ', ince)
assert ')SVG"' not in ince and ince.isascii()
open(os.path.join(kok, 'user', 'rt', 'airblade_logo.hpp'), 'w', encoding='utf-8', newline='\n').write(
    '#pragma once\n\nnamespace airblade {\n\ninline constexpr char LOGO[] = R"SVG(' + ince + ')SVG";\n\n}\n')
