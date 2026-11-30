"""Build the single-screen Cefalón dashboard for a 240 × 240 GC9A01."""
import argparse
import io
import re
import zlib
from pathlib import Path

from PIL import Image
from playwright.sync_api import sync_playwright

WIDTH = 240
COLOR_COUNT = 48


def render(page, design):
    # Reuse the mascot from the supplied SVG without running the HTML script.
    defs = re.search(r"<defs>(.*?)</defs>", design, re.S).group(1)
    page.set_content('''
    <style>html,body{margin:0;background:#000} svg{display:block}
    text{font-family:"Segoe UI",sans-serif;text-anchor:middle}
    .label{fill:#a2b7ca;font-size:10px;font-weight:700;letter-spacing:1px}
    .number{fill:#f1f8ff;font-size:28px;font-weight:700;letter-spacing:-1px;
      font-variant-numeric:tabular-nums}
    .detail{fill:#d5e4f2;font-size:12px;font-weight:600}
    </style>
    <svg xmlns="http://www.w3.org/2000/svg" width="240" height="240" viewBox="0 0 240 240">
      <defs>''' + defs + '''</defs>
      <rect width="240" height="240" fill="#000"/>
      <g fill="#31506b">
        <circle cx="59" cy="38" r="1"/><circle cx="182" cy="38" r="1"/>
        <circle cx="30" cy="91" r=".8"/><circle cx="211" cy="97" r="1"/>
        <circle cx="15" cy="114" r="1"/><circle cx="224" cy="114" r=".8"/>
        <circle cx="35" cy="171" r="1"/><circle cx="204" cy="172" r=".8"/>
        <circle cx="52" cy="196" r=".8"/><circle cx="187" cy="196" r="1"/>
      </g>
      <g font-size="9" font-weight="700">
        <g fill="#a2b7ca">
          <text x="41" y="94">02</text><text x="199" y="94">03</text>
          <text x="24" y="152">04</text><text x="216" y="152">05</text>
          <text x="120" y="231">01</text>
        </g>
      </g>
      <rect x="87" y="14" width="66" height="18" rx="9" fill="#21170d" stroke="#815c34"/>
      <path d="M97 27v-4m-2 2a3 3 0 0 1 4-4m-6 3a5 5 0 0 1 6-5"
            fill="none" stroke="#ffca8c" stroke-linecap="round"/>
      <text x="121" y="26" fill="#ffd9af" font-size="9" font-weight="750"
            letter-spacing=".4">GW UG63</text>
      <text x="120" y="49" fill="#eaf5ff" font-size="13" font-weight="750"
            letter-spacing="2.8">CEFALÓN</text>
      <g transform="translate(120 80)">
        <ellipse rx="44" ry="16" transform="rotate(-16)" fill="none" stroke="#244661"/>
        <ellipse rx="42" ry="14" transform="rotate(17)" fill="none" stroke="#183240"
                 stroke-dasharray="2 3"/>
        <g transform="scale(.48) translate(-124 -105)">
          <use href="#p-body" fill="url(#g-body)"/>
          <path d="M80 100c6-17 15-26 26-26 9 0 16 4 26 3" fill="none"
                stroke="#fff" stroke-width="2.4" stroke-linecap="round" opacity=".55"/>
          <ellipse cx="108" cy="108" rx="8" ry="13" transform="rotate(-15 108 108)" fill="url(#g-eye)"/>
          <ellipse cx="138" cy="103" rx="8" ry="13" transform="rotate(-12 138 103)" fill="url(#g-eye)"/>
        </g>
        <circle cx="-38" cy="10" r="2.5" fill="#34c9ff"/>
        <circle cx="40" cy="-10" r="4" fill="#392019"/>
        <circle cx="40" cy="-10" r="2.6" fill="url(#g-relay)"/>
      </g>
      <rect x="64" y="108" width="112" height="17" rx="8.5" fill="#0c151e" stroke="#2b435a"/>
      <text x="120" y="120" fill="#bbd8ee" font-size="9" font-weight="650"
            letter-spacing=".7">LoRa P2P</text>

      <path d="M120 136v53" stroke="#233647"/>
      <text x="77" y="141" class="label" style="fill:#64cdff">RSSI · dBm</text>
      <text x="163" y="141" class="label" style="fill:#74e0c6">TEMP · °C</text>
      <text x="163" y="169" class="number">24,6</text>
      <text x="163" y="187" class="detail">HUM 63 % · DEMO</text>

      <path d="M66 197h108" stroke="#233647"/>
      <circle cx="63" cy="205" r="2.2" fill="#78e5d6"/>
      <text x="91" y="208" fill="#a5e4db" font-size="8.5" font-weight="650">ACTIVO</text>
      <circle cx="126" cy="205" r="2.8" fill="none" stroke="#6c6459"/>
      <text x="155" y="208" fill="#b1aaa0" font-size="8.5" font-weight="650">SIN SEÑAL</text>
    </svg>''')
    return Image.open(io.BytesIO(page.screenshot())).convert("RGB")


def array(values, fmt, columns):
    return "\n".join(
        "  " + ", ".join(fmt % value for value in values[i:i + columns]) + ","
        for i in range(0, len(values), columns)
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("design", type=Path)
    parser.add_argument("browser", type=Path)
    parser.add_argument("header", type=Path)
    parser.add_argument("--preview", type=Path)
    args = parser.parse_args()
    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(executable_path=str(args.browser))
        page = browser.new_page(viewport={"width": WIDTH, "height": WIDTH})
        page.route("**/*", lambda route: route.abort())
        image = render(page, args.design.read_text(encoding="utf-8"))
        browser.close()

    indexed = image.quantize(colors=COLOR_COUNT, dither=Image.Dither.NONE)
    palette = indexed.getpalette()[:COLOR_COUNT * 3]
    rgb565 = [(r >> 3) << 11 | (g >> 2) << 5 | b >> 3
              for r, g, b in zip(palette[::3], palette[1::3], palette[2::3])]
    if rgb565[indexed.getpixel((0, 0))] != 0:
        raise RuntimeError("The dashboard background must be pure RGB565 black")

    codec = zlib.compressobj(9, zlib.DEFLATED, -12, 8, zlib.Z_FIXED)
    pixels = indexed.tobytes()
    blob = codec.compress(pixels) + codec.flush()
    if zlib.decompress(blob, -12) != pixels:
        raise RuntimeError("Dashboard compression failed")
    args.header.write_text(
        "// Generated by tools/render_cefalon.py.\n#pragma once\n#include <stdint.h>\n\n"
        "namespace cefalon {\n"
        f"const uint16_t dashboardColors[] = {{\n{array(rgb565, '0x%04x', 12)}\n}};\n"
        f"const uint8_t dashboardData[] = {{\n{array(blob, '0x%02x', 16)}\n}};\n"
        "}  // namespace cefalon\n",
        encoding="utf-8",
    )
    if args.preview:
        colors = [((v >> 11) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31)
                  for v in rgb565]
        preview = Image.new("RGB", image.size)
        preview.putdata([colors[index] for index in pixels])
        args.preview.parent.mkdir(parents=True, exist_ok=True)
        preview.save(args.preview)
    print(f"Dashboard: {len(blob):,} bytes, fondo RGB565 0x0000")


if __name__ == "__main__":
    main()
