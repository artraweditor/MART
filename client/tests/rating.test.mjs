import test from "node:test";
import assert from "node:assert/strict";
import { effectiveMarks, marksPatch, describe } from "../dist/app/rating.js";

test("the .arp rating wins once it has one", () => {
    const p = { General: { Rank: 2, ColorLabel: 0 } };
    const m = effectiveMarks(p, { rating: 5, label: 1 });
    assert.deepEqual(m, { rating: 2, label: 0, fromXmp: false });
});

test("a cleared rating (Rank 0) stays cleared whatever the .xmp says", () => {
    const m = effectiveMarks(
        { General: { Rank: 0, ColorLabel: 0 } },
        { rating: 4, label: 2 },
    );
    assert.deepEqual(m, { rating: 0, label: 0, fromXmp: false });
});

test("without a Rank the .xmp supplies the marks", () => {
    const m = effectiveMarks(
        { General: { ColorLabel: 0, InTrash: false } },
        { rating: 4, label: 2 },
    );
    assert.deepEqual(m, { rating: 4, label: 2, fromXmp: true });
    const l = effectiveMarks({ General: { Rank: -1, ColorLabel: 3 } }, {
        rating: 1,
        label: 2,
    });
    assert.deepEqual(l, { rating: 1, label: 3, fromXmp: true });
});

test("no Rank and no .xmp: nothing, or the label of the .arp", () => {
    assert.deepEqual(effectiveMarks({}, undefined), {
        rating: 0,
        label: 0,
        fromXmp: false,
    });
    assert.deepEqual(effectiveMarks({ General: { ColorLabel: 4 } }, null), {
        rating: 0,
        label: 4,
        fromXmp: false,
    });
    // an .xmp with nothing in it changes nothing
    assert.equal(
        effectiveMarks({}, { rating: 0, label: 0 }).fromXmp,
        false,
    );
});

test("the patch writes both and stays in range", () => {
    assert.deepEqual(marksPatch({ rating: 3, label: 5 }), {
        General: { Rank: 3, ColorLabel: 5 },
    });
    assert.deepEqual(marksPatch({ rating: 9, label: -2 }), {
        General: { Rank: 5, ColorLabel: 0 },
    });
});

test("describe", () => {
    assert.equal(describe({ rating: 0, label: 0 }), "not rated");
    assert.equal(describe({ rating: 1, label: 4 }), "1 of 5 stars, Blue");
});
