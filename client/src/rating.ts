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

// Star rating and colour label of the image: read from and written to the
// [General] group of the .arp sidecar (Rank, ColorLabel), where ART keeps them.
// An .xmp sidecar, if there is one, supplies them for an image that the .arp
// has no rating for yet (read-only: it is never written).

import type { Params, Patch } from "./live.js";
import { el, openSheet } from "./sheet.js";

export interface Marks {
    /** 0: none, 1..5 stars */
    rating: number;
    /** 0: none, 1..5 */
    label: number;
}

export const LABELS = [
    { n: 1, name: "Red", color: "#e5534b" },
    { n: 2, name: "Yellow", color: "#e8c93a" },
    { n: 3, name: "Green", color: "#57ab5a" },
    { n: 4, name: "Blue", color: "#4c8dff" },
    { n: 5, name: "Purple", color: "#a371f7" },
];

const clamp = (v: unknown, lo: number, hi: number): number => {
    const n = Number(v);
    return Number.isFinite(n) ? Math.min(hi, Math.max(lo, Math.round(n))) : lo;
};

/**
 * What the image has: the .arp's marks if it has a rating (Rank >= 0; ART
 * writes no Rank for an image that was never rated, and 0 for one whose
 * rating was cleared), else the .xmp's (the label of the .arp wins if it has
 * one). `fromXmp` says that the .xmp is the source.
 */
export function effectiveMarks(
    params: Params,
    xmp: Marks | null | undefined,
): Marks & { fromXmp: boolean } {
    const g = params["General"] ?? {};
    const rank = g["Rank"] === undefined ? -1 : clamp(g["Rank"], -1, 5);
    const label = clamp(g["ColorLabel"], 0, 5);
    if (rank >= 0 || !xmp)
        return { rating: Math.max(rank, 0), label, fromXmp: false };
    return {
        rating: clamp(xmp.rating, 0, 5),
        label: label || clamp(xmp.label, 0, 5),
        fromXmp: xmp.rating > 0 || (label === 0 && xmp.label > 0),
    };
}

/** the patch that stores marks in the .arp (both, so that it becomes the source) */
export function marksPatch(m: Marks): Patch {
    return {
        General: {
            Rank: clamp(m.rating, 0, 5),
            ColorLabel: clamp(m.label, 0, 5),
        },
    };
}

export function describe(m: Marks): string {
    const label = LABELS.find((l) => l.n === m.label)?.name;
    const parts = [m.rating ? `${m.rating} of 5 stars` : "", label ?? ""];
    return parts.filter(Boolean).join(", ") || "not rated";
}

export interface RatingHost {
    /** the current marks (the .arp's, or the .xmp's if the .arp has none) */
    marks(): Marks & { fromXmp: boolean };
    /** store them in the .arp */
    set(m: Marks): void;
}

export function showRating(host: RatingHost): void {
    const sheet = openSheet("Rating and label");
    const stars = el("div", { class: "rate-stars" });
    const labels = el("div", { class: "rate-labels" });
    const note = el("p", { class: "muted" });
    sheet.body.append(stars, labels, note);

    const render = (): void => {
        const m = host.marks();
        const change = (n: Marks): void => {
            host.set(n);
            render();
        };
        stars.replaceChildren();
        for (let i = 1; i <= 5; i++) {
            const b = el("button", {
                class: "star" + (i <= m.rating ? " on" : ""),
                type: "button",
                text: i <= m.rating ? "★" : "☆",
            });
            b.setAttribute("aria-label", `${i} star${i > 1 ? "s" : ""}`);
            b.setAttribute("aria-pressed", String(i === m.rating));
            // the star of the current rating again clears it
            b.addEventListener("click", () =>
                change({ ...m, rating: i === m.rating ? 0 : i }),
            );
            stars.append(b);
        }
        labels.replaceChildren();
        const none = el("button", {
            class: "chip",
            type: "button",
            text: "No label",
        });
        none.setAttribute("aria-pressed", String(m.label === 0));
        none.addEventListener("click", () => change({ ...m, label: 0 }));
        labels.append(none);
        for (const l of LABELS) {
            const b = el("button", {
                class: "swatch" + (l.n === m.label ? " on" : ""),
                type: "button",
                title: l.name,
            });
            b.style.background = l.color;
            b.setAttribute("aria-label", l.name);
            b.setAttribute("aria-pressed", String(l.n === m.label));
            b.addEventListener("click", () =>
                change({ ...m, label: l.n === m.label ? 0 : l.n }),
            );
            labels.append(b);
        }
        note.textContent = m.fromXmp
            ? "Shown from the .xmp sidecar. Changing either value saves both in the .arp sidecar, which then takes over."
            : "Stored in the .arp sidecar when you save.";
    };
    render();
}
