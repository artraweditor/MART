/*
 *
 *  This file is part of MART.
 *
 *  Copyright 2026 Alberto Griggio <alberto.griggio@gmail.com>
 *
 *  MART is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  MART is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with MART.  If not, see <http://www.gnu.org/licenses/>.
 */

// The rating and label sheet, in headless Chrome:
//   node tests/ui_rating.mjs [http://localhost:8080] [outdir] [image]
// Needs a running host with an image that has no Rank in its .arp and an .xmp
// sidecar with Rating=4 and Label=Blue; `image` is its path, to check the .arp.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { launch, sleep } from "./cdp.mjs";

const base = process.argv[2] ?? "http://localhost:8080";
const out = process.argv[3] ?? tmpdir();
const image = process.argv[4];
const b = await launch({ out });
const { js, shot } = b;
const stars = () =>
    js(`document.querySelectorAll(".rate-stars .star.on").length`);
const label = () =>
    js(
        `(document.querySelector(".rate-labels .swatch.on")||{}).title||""`,
    );
const click = (sel, i = 0) =>
    js(`document.querySelectorAll(${JSON.stringify(sel)})[${i}].click()`);
try {
    await b.goto(base);
    await sleep(3000);
    await click("#rate");
    await sleep(300);
    assert.equal(await stars(), 4, "the rating of the .xmp");
    assert.equal(await label(), "Blue", "the label of the .xmp");
    assert.match(
        await js(`document.querySelector("#sheet .muted").textContent`),
        /\.xmp/,
    );
    await shot("ui-rating-1.png");

    await click(".rate-stars .star", 1); // 2 stars
    await click(".rate-labels .swatch", 2); // green
    await sleep(300);
    assert.equal(await stars(), 2);
    assert.equal(await label(), "Green");
    assert.doesNotMatch(
        await js(`document.querySelector("#sheet .muted").textContent`),
        /Shown from/,
        "the .arp is the source now",
    );
    await click(".rate-stars .star", 1); // the same star again: clear
    await sleep(300);
    assert.equal(await stars(), 0);
    await click(".rate-stars .star", 3); // 4 stars
    await click(".rate-labels .swatch", 2); // green again: clear
    assert.equal(await label(), "");
    await click(".rate-labels .swatch", 1); // yellow (2)
    await sleep(2000);
    await shot("ui-rating-2.png");
    await js(
        `document.dispatchEvent(new KeyboardEvent("keydown",{key:"Escape"}))`,
    );
    await click("#save");
    await sleep(2000);
    if (image) {
        const arp = readFileSync(image + ".arp", "utf8");
        const g = arp.match(/\[General\]\n([^[]*)/)[1];
        assert.match(g, /Rank=4/);
        assert.match(g, /ColorLabel=2/);
        console.log(g.trim());
    }
    console.log("ui_rating: ok");
} finally {
    await b.close?.();
}
