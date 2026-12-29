/*
 * SPDX-License-Identifier: LicenseRef-EPSL-1.2
 *
 * Copyright (C) 2025 - 2026 emexlab
 *
 * This file is part of Nyxian.
 *
 * Licensed under the emexLabs Public Source License, version 1.2
 * (EPSL 1.2).
 *
 * Private use and modification are permitted under the license.
 * Redistribution of source or binaries, modified or unmodified,
 * requires prior written permission from emexLabs.
 *
 * External deployment is subject to the source-availability
 * requirements and other conditions of the license.
 *
 * Provided "AS IS", without warranty, to the extent permitted by law.
 *
 * See LICENSE for the full license terms.
 */

function buildBootScene(env) {
    const { width, height, reduceMotion } = env;
    const unit = Math.min(width, height);
    const cx = width * 0.5;
    const cy = height * 0.5;
    const r = unit * 0.21;

    // Deterministic PRNG so facets and sparse stars stay consistent across boots.
    let seed = 0x7A39E1B5;
    function rand() {
        seed = (seed * 1664525 + 1013904223) >>> 0;
        return seed / 4294967296;
    }

    function clamp01(v) {
        return Math.max(0, Math.min(1, v));
    }

    function withAlpha(hex6, alpha) {
        const byte = Math.max(0, Math.min(255, Math.round(clamp01(alpha) * 255)));
        const h = byte.toString(16);
        return hex6 + (h.length === 1 ? "0" + h : h);
    }

    /* pure OLED pitch-black palette with modern violet and orchid accents */
    const palette = {
        bg: "#000000",
        coronaInner: "#8B5CF6",
        coronaMid: "#5B21B6",
        coronaOuter: "#2E1065",
        sphereStops: ["#C084FC", "#7E22CE", "#4C1D95", "#240A4A", "#0D031D"],
        facetOverlays: [
            "#07001480",
            "#0E02225C",
            "#1804383C",
            "#2E0B601E",
            "#C084FC14",
            "#D8B4FE1C",
            "#E9D5FF26",
            "#F5F3FF34",
        ],
        specSheen: "#F5F3FF",
        specMid: "#DDD6FE",
        terminator: "#04000B",
        castShadow: "#030008",
        rimEdge: "#C084FC30",
        rimHighlight: "#F5F3FF9E",
        rimGlow: "#C084FC42",
        rimBounce: "#A855F72E",
        ringFront: ["#E9D5FF", "#A855F7", "#6D28D9", "#3B0764", "#581C87"],
        ringBack: ["#7E22CE", "#4C1D95", "#240A4A", "#15052E", "#2E1065"],
        innerBandFront: "#C084FC42",
        innerBandBack: "#6D28D92E",
        ringEdgeFront: "#F3E8FF85",
        ringEdgeBack: "#A855F73E",
        railBase: "#C084FC24",
        sweepGlowFront: "#D946EF",
        sweepCoreFront: "#F5F3FF",
        sweepGlowBack: "#A855F7",
        sweepCoreBack: "#E9D5FF",
        dustColors: ["#FFFFFF", "#DDD6FE", "#CFE2FF"],
        starTints: ["#FFFFFF", "#E9D5FF", "#D8ECFF", "#F5D0FE"],
        starCore: "#FFFFFF",
    };

    // MARK: - Ring Geometry

    const tilt = 0.24; // radians; subtle downward-right slant
    const cosT = Math.cos(tilt);
    const sinT = Math.sin(tilt);

    const rxInner0 = r * 1.15;
    const ryInner0 = r * 0.258;
    const rxInner1 = r * 1.22;
    const ryInner1 = r * 0.274;
    const rxMain0 = r * 1.28;
    const ryMain0 = r * 0.288;
    const rxMain1 = r * 1.56;
    const ryMain1 = r * 0.351;
    const rxEdge = r * 1.575;
    const ryEdge = r * 0.355;
    const rxRail = r * 1.66;
    const ryRail = r * 0.374;

    // Rotated bounding box enclosing the outermost rail with margin.
    const maxRingX = Math.sqrt(Math.pow(rxRail * cosT, 2) + Math.pow(ryRail * sinT, 2));
    const maxRingY = Math.sqrt(Math.pow(rxRail * sinT, 2) + Math.pow(ryRail * cosT, 2));
    const ringPad = r * 0.14;
    const ringBoxW = (maxRingX + ringPad) * 2;
    const ringBoxH = (maxRingY + ringPad) * 2;
    const ringBoxX = cx - ringBoxW * 0.5;
    const ringBoxY = cy - ringBoxH * 0.5;

    function ellipsePt(rx, ry, angle, offX, offY) {
        const lx = rx * Math.cos(angle);
        const ly = ry * Math.sin(angle);
        return [
            cx + (offX || 0) + lx * cosT - ly * sinT,
            cy + (offY || 0) + lx * sinT + ly * cosT,
        ];
    }

    function buildAnnularArcPath(startAngle, endAngle, steps, rxOut, ryOut, rxIn, ryIn, localX, localY) {
        const cmds = [];
        for (let s = 0; s <= steps; s++) {
            const a = startAngle + ((endAngle - startAngle) * s) / steps;
            const pt = ellipsePt(rxOut, ryOut, a, 0, 0);
            cmds.push([s === 0 ? "M" : "L", pt[0] - localX, pt[1] - localY]);
        }
        for (let s = steps; s >= 0; s--) {
            const a = startAngle + ((endAngle - startAngle) * s) / steps;
            const pt = ellipsePt(rxIn, ryIn, a, 0, 0);
            cmds.push(["L", pt[0] - localX, pt[1] - localY]);
        }
        cmds.push(["Z"]);
        return cmds;
    }

    function buildCurvePath(startAngle, endAngle, steps, rx, ry, localX, localY, offX, offY) {
        const cmds = [];
        for (let s = 0; s <= steps; s++) {
            const a = startAngle + ((endAngle - startAngle) * s) / steps;
            const pt = ellipsePt(rx, ry, a, offX, offY);
            cmds.push([s === 0 ? "M" : "L", pt[0] - localX, pt[1] - localY]);
        }
        return cmds;
    }

    function buildSweepAnims(isFront, targetAlpha) {
        if (reduceMotion) return [];
        const cycle = 5.0;
        if (isFront) {
            // Constant-velocity arc across the front (0.00 -> 0.50).
            return [
                {
                    id: "sweep-start",
                    type: "keyframe",
                    keyPath: "strokeStart",
                    values: [0.0, 0.0, 0.75, 1.0, 0.0],
                    keyTimes: [0.0, 0.1, 0.4, 0.5, 1.0],
                    duration: cycle,
                    repeat: "infinite",
                    calculationMode: "linear",
                },
                {
                    id: "sweep-end",
                    type: "keyframe",
                    keyPath: "strokeEnd",
                    values: [0.0, 0.25, 1.0, 1.0, 0.0],
                    keyTimes: [0.0, 0.1, 0.4, 0.5, 1.0],
                    duration: cycle,
                    repeat: "infinite",
                    calculationMode: "linear",
                },
                {
                    id: "sweep-alpha",
                    type: "keyframe",
                    keyPath: "opacity",
                    values: [0.0, targetAlpha, targetAlpha, 0.0, 0.0],
                    keyTimes: [0.0, 0.05, 0.45, 0.5, 1.0],
                    duration: cycle,
                    repeat: "infinite",
                    calculationMode: "linear",
                },
            ];
        }
        // Returns smoothly behind the planet (0.50 -> 1.00).
        return [
            {
                id: "sweep-start",
                type: "keyframe",
                keyPath: "strokeStart",
                values: [0.0, 0.0, 0.0, 0.75, 1.0],
                keyTimes: [0.0, 0.5, 0.6, 0.9, 1.0],
                duration: cycle,
                repeat: "infinite",
                calculationMode: "linear",
            },
            {
                id: "sweep-end",
                type: "keyframe",
                keyPath: "strokeEnd",
                values: [0.0, 0.0, 0.25, 1.0, 1.0],
                keyTimes: [0.0, 0.5, 0.6, 0.9, 1.0],
                duration: cycle,
                repeat: "infinite",
                calculationMode: "linear",
            },
            {
                id: "sweep-alpha",
                type: "keyframe",
                keyPath: "opacity",
                values: [0.0, 0.0, targetAlpha, targetAlpha, 0.0],
                keyTimes: [0.0, 0.5, 0.55, 0.95, 1.0],
                duration: cycle,
                repeat: "infinite",
                calculationMode: "linear",
            },
        ];
    }

    function buildRingHalf(id, isFront) {
        const a0 = isFront ? 0 : Math.PI;
        const a1 = isFront ? Math.PI : Math.PI * 2;
        // Front sweeps left -> right (PI -> 0); back returns right -> left (2PI -> PI).
        const s0 = isFront ? Math.PI : Math.PI * 2;
        const s1 = isFront ? 0 : Math.PI;

        const sweepGlow = isFront ? palette.sweepGlowFront : palette.sweepGlowBack;
        const sweepCore = isFront ? palette.sweepCoreFront : palette.sweepCoreBack;
        const staticStart = isFront ? 0.16 : 0.0;
        const staticEnd = isFront ? 0.62 : 0.0;
        const staticGlowAlpha = reduceMotion ? (isFront ? 0.32 : 0.0) : 0.0;
        const staticCoreAlpha = reduceMotion ? (isFront ? 0.92 : 0.0) : 0.0;
        const sweepPath = buildCurvePath(s0, s1, 36, rxRail, ryRail, 0, 0, 0, 0);

        return {
            id: id,
            type: "layer",
            frame: [0, 0, width, height],
            sublayers: [
                {
                    type: "gradient",
                    gradientType: "axial",
                    frame: [ringBoxX, ringBoxY, ringBoxW, ringBoxH],
                    colors: isFront ? palette.ringFront : palette.ringBack,
                    locations: [0.0, 0.25, 0.52, 0.78, 1.0],
                    start: [0.04, 0.24],
                    end: [0.96, 0.76],
                    opacity: isFront ? 0.90 : 0.72,
                    mask: {
                        type: "shape",
                        frame: [0, 0, ringBoxW, ringBoxH],
                        fill: "#FFFFFF",
                        path: buildAnnularArcPath(a0, a1, 36, rxMain1, ryMain1, rxMain0, ryMain0, ringBoxX, ringBoxY),
                    },
                },
                {
                    type: "shape",
                    frame: [0, 0, width, height],
                    fill: isFront ? palette.innerBandFront : palette.innerBandBack,
                    path: buildAnnularArcPath(a0, a1, 32, rxInner1, ryInner1, rxInner0, ryInner0, 0, 0),
                },
                {
                    type: "shape",
                    frame: [0, 0, width, height],
                    stroke: isFront ? palette.ringEdgeFront : palette.ringEdgeBack,
                    lineWidth: Math.max(0.85, r * 0.011),
                    lineCap: "butt",
                    path: buildCurvePath(a0, a1, 36, rxEdge, ryEdge, 0, 0, 0, 0),
                },
                {
                    type: "shape",
                    frame: [0, 0, width, height],
                    stroke: palette.railBase,
                    lineWidth: Math.max(0.8, r * 0.010),
                    path: buildCurvePath(a0, a1, 36, rxRail, ryRail, 0, 0, 0, 0),
                },
                {
                    type: "shape",
                    frame: [0, 0, width, height],
                    stroke: sweepGlow,
                    lineWidth: Math.max(4.2, r * 0.060),
                    lineCap: "round",
                    strokeStart: staticStart,
                    strokeEnd: staticEnd,
                    opacity: staticGlowAlpha,
                    path: sweepPath,
                    animations: buildSweepAnims(isFront, isFront ? 0.38 : 0.20),
                },
                {
                    type: "shape",
                    frame: [0, 0, width, height],
                    stroke: sweepCore,
                    lineWidth: Math.max(1.4, r * 0.021),
                    lineCap: "round",
                    strokeStart: staticStart,
                    strokeEnd: staticEnd,
                    opacity: staticCoreAlpha,
                    path: sweepPath,
                    animations: buildSweepAnims(isFront, isFront ? 0.96 : 0.50),
                },
            ],
        };
    }

    // MARK: - Modern Translucent-Faceted Purple Planet

    const grid = 4;
    const pad = r * 1.03;
    const step = (pad * 2) / grid;
    const verts = [];
    for (let j = 0; j <= grid; j++) {
        const row = [];
        for (let i = 0; i <= grid; i++) {
            row.push([r - pad + i * step, r - pad + j * step]);
        }
        verts.push(row);
    }

    const facetBuckets = palette.facetOverlays.map(() => []);
    const lx = -0.58;
    const ly = -0.52;
    const lz = 0.627;

    function pushFacet(a, b, c) {
        const mx = (a[0] + b[0] + c[0]) / 3;
        const my = (a[1] + b[1] + c[1]) / 3;
        const nx = (mx - r) / r;
        const ny = (my - r) / r;
        const d2 = Math.min(0.95, nx * nx + ny * ny);
        const nz = Math.sqrt(Math.max(0.05, 1.0 - d2));
        const ndotl = Math.max(0, nx * lx + ny * ly + nz * lz);
        const shardBias = (rand() - 0.5) * 0.22;
        const intensity = clamp01(ndotl + shardBias);
        const idx = Math.max(0, Math.min(palette.facetOverlays.length - 1, Math.floor(intensity * palette.facetOverlays.length)));
        facetBuckets[idx].push(
            ["M", a[0], a[1]],
            ["L", b[0], b[1]],
            ["L", c[0], c[1]],
            ["Z"]
        );
    }

    for (let j = 0; j < grid; j++) {
        for (let i = 0; i < grid; i++) {
            const p00 = verts[j][i];
            const p10 = verts[j][i + 1];
            const p01 = verts[j + 1][i];
            const p11 = verts[j + 1][i + 1];
            if ((i + j) % 2 === 0) {
                pushFacet(p00, p10, p01);
                pushFacet(p10, p11, p01);
            } else {
                pushFacet(p00, p10, p11);
                pushFacet(p00, p11, p01);
            }
        }
    }

    const facetLayers = [];
    for (let k = 0; k < facetBuckets.length; k++) {
        if (facetBuckets[k].length === 0) continue;
        const color = palette.facetOverlays[k];
        facetLayers.push({
            type: "shape",
            size: [r * 2, r * 2],
            fill: color,
            stroke: color,
            lineWidth: 0.4,
            lineJoin: "round",
            path: facetBuckets[k],
        });
    }

    const planetSphere = {
        id: "planet-sphere",
        type: "layer",
        frame: [cx - r, cy - r, r * 2, r * 2],
        mask: {
            type: "shape",
            frame: [0, 0, r * 2, r * 2],
            fill: "#FFFFFF",
            path: [["E", 0, 0, r * 2, r * 2]],
        },
        sublayers: [
            {
                type: "gradient",
                gradientType: "radial",
                frame: [0, 0, r * 2, r * 2],
                start: [0.30, 0.25],
                end: [1.02, 1.02],
                colors: palette.sphereStops,
                locations: [0.0, 0.28, 0.56, 0.80, 1.0],
            },
            ...facetLayers,
            {
                type: "gradient",
                gradientType: "radial",
                frame: [0, 0, r * 2, r * 2],
                start: [0.27, 0.22],
                end: [0.72, 0.68],
                colors: [
                    withAlpha(palette.specSheen, 0.26),
                    withAlpha(palette.specMid, 0.07),
                    withAlpha(palette.coronaInner, 0.0),
                ],
                locations: [0.0, 0.45, 1.0],
            },
            {
                type: "gradient",
                gradientType: "axial",
                frame: [0, 0, r * 2, r * 2],
                start: [0.22, 0.16],
                end: [0.92, 0.92],
                colors: [
                    withAlpha(palette.terminator, 0.0),
                    withAlpha(palette.terminator, 0.18),
                    withAlpha(palette.terminator, 0.72),
                ],
                locations: [0.0, 0.54, 1.0],
            },
            // Inner Fresnel atmospheric glow on the lit top-left crescent.
            {
                type: "shape",
                frame: [0, 0, r * 2, r * 2],
                stroke: palette.rimGlow,
                lineWidth: Math.max(3.5, r * 0.055),
                lineCap: "round",
                path: [["A", r, r, r - 2.0, Math.PI * 0.88, Math.PI * 1.66, false]],
            },
            {
                type: "shape",
                frame: [0, 0, r * 2, r * 2],
                stroke: withAlpha(palette.specSheen, 0.40),
                lineWidth: Math.max(1.2, r * 0.018),
                lineCap: "round",
                path: [["A", r, r, r - 1.0, Math.PI * 0.92, Math.PI * 1.60, false]],
            },
            // Subtle violet bounce light along the lower-right shadow limb.
            {
                type: "shape",
                frame: [0, 0, r * 2, r * 2],
                stroke: palette.rimBounce,
                lineWidth: Math.max(2.2, r * 0.036),
                lineCap: "round",
                path: [["A", r, r, r - 1.8, Math.PI * 0.08, Math.PI * 0.56, false]],
            },
            // Soft dual-pass shadow cast by the front ring onto the planet face.
            {
                type: "shape",
                frame: [0, 0, r * 2, r * 2],
                stroke: withAlpha(palette.castShadow, 0.42),
                lineWidth: Math.max(5.5, r * 0.11),
                path: buildCurvePath(0, Math.PI, 28, rxMain0 * 1.02, ryMain0 * 1.05, cx - r, cy - r, r * 0.015, r * 0.068),
            },
            {
                type: "shape",
                frame: [0, 0, r * 2, r * 2],
                stroke: withAlpha(palette.castShadow, 0.30),
                lineWidth: Math.max(2.5, r * 0.05),
                path: buildCurvePath(0, Math.PI, 28, rxMain0 * 1.01, ryMain0 * 1.03, cx - r, cy - r, r * 0.012, r * 0.052),
            },
        ],
    };

    const planetRim = {
        id: "planet-rim",
        type: "shape",
        frame: [cx - r, cy - r, r * 2, r * 2],
        stroke: palette.rimEdge,
        lineWidth: 1.1,
        path: [["E", 0, 0, r * 2, r * 2]],
    };

    const planetRimHighlight = {
        id: "planet-rim-highlight",
        type: "shape",
        frame: [cx - r, cy - r, r * 2, r * 2],
        stroke: palette.rimHighlight,
        lineWidth: Math.max(1.0, r * 0.016),
        lineCap: "round",
        path: [["A", r, r, r - 0.5, Math.PI * 0.96, Math.PI * 1.56, false]],
    };

    // MARK: - Sparse Shimmering Starfield (24 stars total)

    function isClearOfPlanet(px, py, padScale) {
        const dx = px - cx;
        const dy = py - cy;
        const lx = dx * cosT + dy * sinT;
        const ly = -dx * sinT + dy * cosT;
        const rxClear = rxRail * 1.14 * padScale;
        const ryClear = Math.max(ryRail * 1.52, r * 1.28) * padScale;
        return (lx * lx) / (rxClear * rxClear) + (ly * ly) / (ryClear * ryClear) > 1.0;
    }

    function buildFlarePath(half, arm, withSecondary) {
        const w = arm * 0.105;
        const cmds = [
            ["M", half, half - arm],
            ["Q", half + w, half - w, half + arm, half],
            ["Q", half + w, half + w, half, half + arm],
            ["Q", half - w, half + w, half - arm, half],
            ["Q", half - w, half - w, half, half - arm],
            ["Z"],
        ];
        if (withSecondary) {
            const mArm = arm * 0.40;
            const mw = mArm * 0.19;
            const d = mArm * Math.SQRT1_2;
            cmds.push(
                ["M", half + d, half - d],
                ["Q", half + mw, half, half + d, half + d],
                ["Q", half, half + mw, half - d, half + d],
                ["Q", half - mw, half, half - d, half - d],
                ["Q", half, half - mw, half + d, half - d],
                ["Z"]
            );
        }
        return cmds;
    }

    function buildStar(sx, sy, arm, tint, idx, isHero, withSecondary) {
        const box = arm * (isHero ? 3.2 : 2.5);
        const half = box * 0.5;
        const dur = (isHero ? 3.0 : 2.6) + (idx % 4) * 0.65 + rand() * 0.5;
        const offset = (idx * 0.53 + rand() * 0.8) % dur;

        const flareAnims = reduceMotion ? [] : [
            {
                id: "shimmer",
                type: "keyframe",
                keyPath: "opacity",
                values: isHero ? [0.58, 1.0, 0.48, 0.92, 0.42, 0.58] : [0.36, 0.88, 0.30, 0.72, 0.36],
                keyTimes: isHero ? [0.0, 0.18, 0.44, 0.70, 0.88, 1.0] : [0.0, 0.24, 0.54, 0.80, 1.0],
                duration: dur,
                beginTime: offset,
                repeat: "infinite",
                calculationMode: "cubic",
            },
            {
                id: "glint-scale",
                type: "keyframe",
                keyPath: "transform.scale",
                values: isHero ? [0.88, 1.18, 0.82, 1.08, 0.88] : [0.84, 1.12, 0.80, 1.02, 0.84],
                keyTimes: [0.0, 0.20, 0.48, 0.74, 1.0],
                duration: dur,
                beginTime: offset,
                repeat: "infinite",
                calculationMode: "cubic",
            },
        ];
        if (!reduceMotion && isHero) {
            const twist = (idx % 2 === 0 ? 1 : -1) * 0.055;
            flareAnims.push({
                id: "glint-rot",
                type: "basic",
                keyPath: "transform.rotation.z",
                from: -twist,
                to: twist,
                duration: dur * 1.6,
                beginTime: offset * 0.5,
                autoreverses: true,
                repeat: "infinite",
                timing: "easeInOut",
            });
        }

        const haloAnims = reduceMotion ? [] : [
            {
                id: "halo-breath",
                type: "keyframe",
                keyPath: "opacity",
                values: isHero ? [0.40, 0.95, 0.34, 0.80, 0.40] : [0.24, 0.68, 0.20, 0.54, 0.24],
                keyTimes: [0.0, 0.20, 0.48, 0.74, 1.0],
                duration: dur,
                beginTime: offset,
                repeat: "infinite",
                calculationMode: "cubic",
            },
            {
                id: "halo-scale",
                type: "keyframe",
                keyPath: "transform.scale",
                values: [0.84, 1.22, 0.80, 1.08, 0.84],
                keyTimes: [0.0, 0.20, 0.48, 0.74, 1.0],
                duration: dur,
                beginTime: offset,
                repeat: "infinite",
                calculationMode: "cubic",
            },
        ];

        const sublayers = [
            {
                type: "gradient",
                gradientType: "radial",
                frame: [0, 0, box, box],
                start: [0.5, 0.5],
                end: [1.0, 1.0],
                colors: [
                    withAlpha(tint, isHero ? 0.52 : 0.32),
                    withAlpha(tint, isHero ? 0.16 : 0.08),
                    withAlpha(tint, 0.0),
                ],
                locations: [0.0, 0.34, 1.0],
                opacity: isHero ? 0.78 : 0.52,
                animations: haloAnims,
            },
            {
                type: "shape",
                frame: [0, 0, box, box],
                fill: tint,
                opacity: isHero ? 0.88 : 0.70,
                path: buildFlarePath(half, arm, withSecondary),
                animations: flareAnims,
            },
        ];

        if (isHero) {
            const coreR = Math.max(1.1, arm * 0.13);
            sublayers.push({
                type: "shape",
                frame: [0, 0, box, box],
                fill: palette.starCore,
                opacity: 0.96,
                path: [["E", half - coreR, half - coreR, coreR * 2, coreR * 2]],
                animations: reduceMotion ? [] : [
                    {
                        id: "core-spark",
                        type: "basic",
                        keyPath: "opacity",
                        from: 0.72,
                        to: 1.0,
                        duration: dur * 0.5,
                        beginTime: offset,
                        autoreverses: true,
                        repeat: "infinite",
                        timing: "easeInOut",
                    },
                ],
            });
        }

        return {
            type: "layer",
            frame: [sx - half, sy - half, box, box],
            sublayers: sublayers,
        };
    }
    
    /* twinkle twinkle little star... */
    const dustBuckets = [[], [], []];
    const dustTarget = 14;
    let dustCount = 0;
    let attempts = 0;
    const marginX = Math.max(18, width * 0.06);
    const marginY = Math.max(28, height * 0.06);
    while (dustCount < dustTarget && attempts < 250) {
        attempts++;
        const px = marginX + rand() * Math.max(1, width - marginX * 2);
        const py = marginY + rand() * Math.max(1, height - marginY * 2);
        if (!isClearOfPlanet(px, py, 1.06)) continue;
        const rad = 0.65 + Math.pow(rand(), 1.6) * 0.90;
        dustBuckets[dustCount % 3].push(["E", px - rad, py - rad, rad * 2, rad * 2]);
        dustCount++;
    }

    const dustLayers = dustBuckets.map((cmds, g) => ({
        type: "shape",
        frame: [0, 0, width, height],
        fill: palette.dustColors[g],
        opacity: 0.58,
        path: cmds,
        animations: reduceMotion ? [] : [
            {
                id: "dust-shimmer",
                type: "keyframe",
                keyPath: "opacity",
                values: [0.20, 0.78, 0.28, 0.62, 0.20],
                keyTimes: [0.0, 0.28, 0.58, 0.84, 1.0],
                duration: 3.8 + g * 1.3,
                beginTime: g * 1.1,
                repeat: "infinite",
                calculationMode: "cubic",
            },
        ],
    }));

    const heroSpecs = [
        [0.16, 0.25, 0.030, 0, true],
        [0.82, 0.14, 0.025, 1, false],
        [0.14, 0.67, 0.027, 2, false],
        [0.86, 0.39, 0.024, 0, false],
        [0.76, 0.86, 0.029, 3, true],
    ];

    const midSpecs = [
        [0.46, 0.11, 0.015, 0],
        [0.29, 0.33, 0.013, 2],
        [0.71, 0.28, 0.014, 1],
        [0.48, 0.89, 0.015, 0],
        [0.85, 0.64, 0.013, 3],
    ];

    const starLayers = [...dustLayers];
    heroSpecs.forEach(([nx, ny, armRatio, tintIdx, cross], idx) => {
        const sx = nx * width;
        const sy = ny * height;
        if (!isClearOfPlanet(sx, sy, 1.0)) return;
        const arm = Math.max(7.0, unit * armRatio);
        starLayers.push(buildStar(sx, sy, arm, palette.starTints[tintIdx], idx, true, cross));
    });
    midSpecs.forEach(([nx, ny, armRatio, tintIdx], idx) => {
        const sx = nx * width;
        const sy = ny * height;
        if (!isClearOfPlanet(sx, sy, 1.0)) return;
        const arm = Math.max(4.5, unit * armRatio);
        starLayers.push(buildStar(sx, sy, arm, palette.starTints[tintIdx], idx + 5, false, false));
    });


    /* Shooting stars, the weeknd OWO */

    function buildShootingStar(id, x0, y0, x1, y1, tailLen, coreH, headR, cycle, beginTime, peakAlpha, flyFraction) {
        const dx = x1 - x0;
        const dy = y1 - y0;
        const angle = Math.atan2(dy, dx);
        const glowH = coreH * 3.4;
        const haloR = headR * 3.8;
        const fadeInT = flyFraction * 0.16;
        const fadeOutT = flyFraction * 0.72;
        const peakTailT = flyFraction * 0.36;

        return {
            id: id,
            type: "layer",
            size: [0, 0],
            position: [x0, y0],
            anchor: [0.5, 0.5],
            transform: { rz: angle },
            opacity: 0.0,
            sublayers: [
                {
                    type: "gradient",
                    gradientType: "axial",
                    size: [tailLen, glowH],
                    anchor: [1.0, 0.5],
                    position: [0, 0],
                    cornerRadius: glowH * 0.5,
                    masksToBounds: true,
                    start: [0.0, 0.5],
                    end: [1.0, 0.5],
                    colors: ["#A855F700", "#A855F728", "#C084FC58", "#F3E8FF85"],
                    locations: [0.0, 0.44, 0.84, 1.0],
                    animations: [
                        {
                            id: "tail-glow-len",
                            type: "keyframe",
                            keyPath: "transform.scale.x",
                            values: [0.16, 1.0, 0.30, 0.16],
                            keyTimes: [0.0, peakTailT, flyFraction, 1.0],
                            duration: cycle,
                            beginTime: beginTime,
                            repeat: "infinite",
                            calculationMode: "linear",
                        },
                    ],
                },
                {
                    type: "gradient",
                    gradientType: "axial",
                    size: [tailLen * 0.92, coreH],
                    anchor: [1.0, 0.5],
                    position: [0, 0],
                    cornerRadius: coreH * 0.5,
                    masksToBounds: true,
                    start: [0.0, 0.5],
                    end: [1.0, 0.5],
                    colors: ["#C084FC00", "#D8B4FE66", "#F5F3FFE8", "#FFFFFF"],
                    locations: [0.0, 0.40, 0.84, 1.0],
                    animations: [
                        {
                            id: "tail-core-len",
                            type: "keyframe",
                            keyPath: "transform.scale.x",
                            values: [0.16, 1.0, 0.30, 0.16],
                            keyTimes: [0.0, peakTailT, flyFraction, 1.0],
                            duration: cycle,
                            beginTime: beginTime,
                            repeat: "infinite",
                            calculationMode: "linear",
                        },
                    ],
                },
                {
                    type: "gradient",
                    gradientType: "radial",
                    frame: [-haloR, -haloR, haloR * 2, haloR * 2],
                    start: [0.5, 0.5],
                    end: [1.0, 1.0],
                    colors: ["#FFFFFFD8", "#D8B4FE58", "#A855F700"],
                    locations: [0.0, 0.35, 1.0],
                },
                {
                    type: "shape",
                    frame: [-headR, -headR, headR * 2, headR * 2],
                    fill: "#FFFFFF",
                    path: [["E", 0, 0, headR * 2, headR * 2]],
                },
            ],
            animations: [
                {
                    id: "streak-move",
                    type: "keyframe",
                    keyPath: "position",
                    values: [[x0, y0], [x1, y1], [x0, y0], [x0, y0]],
                    keyTimes: [0.0, flyFraction, Math.min(0.99, flyFraction + 0.002), 1.0],
                    duration: cycle,
                    beginTime: beginTime,
                    repeat: "infinite",
                    calculationMode: "linear",
                },
                {
                    id: "streak-alpha",
                    type: "keyframe",
                    keyPath: "opacity",
                    values: [0.0, peakAlpha, peakAlpha * 0.90, 0.0, 0.0],
                    keyTimes: [0.0, fadeInT, fadeOutT, flyFraction, 1.0],
                    duration: cycle,
                    beginTime: beginTime,
                    repeat: "infinite",
                    calculationMode: "linear",
                },
            ],
        };
    }

    const shootingStarLayers = [];
    if (!reduceMotion) {
        // Upper sky meteor (drifts downward-right, clear above planet in portrait & landscape).
        const m1y0 = Math.min(height * 0.14, cy - r * 1.55);
        const m1y1 = Math.min(height * 0.25, cy - r * 1.25);
        shootingStarLayers.push(
            buildShootingStar(
                "meteor-upper",
                width * 0.12, m1y0,
                width * 0.88, m1y1,
                Math.min(130, unit * 0.28),
                1.8, 1.45,
                9.2, 1.2, 0.96, 0.088
            )
        );

        // Lower sky meteor (fainter, opposite drift, clear below planet).
        const m2y0 = Math.min(height * 0.86, Math.max(height * 0.73, cy + r * 1.32));
        const m2y1 = Math.min(height * 0.92, Math.max(height * 0.85, cy + r * 1.62));
        shootingStarLayers.push(
            buildShootingStar(
                "meteor-lower",
                width * 0.86, m2y0,
                width * 0.16, m2y1,
                Math.min(105, unit * 0.23),
                1.45, 1.2,
                13.7, 5.3, 0.78, 0.056
            )
        );
    }

    // MARK: - Scene Assembly

    const coronaSize = r * 3.8;
    const planetAmbient = {
        id: "planet-ambient-glow",
        type: "gradient",
        gradientType: "radial",
        frame: [cx - coronaSize * 0.5, cy - coronaSize * 0.5, coronaSize, coronaSize],
        start: [0.5, 0.5],
        end: [1.0, 1.0],
        colors: [
            withAlpha(palette.coronaInner, 0.24),
            withAlpha(palette.coronaMid, 0.10),
            withAlpha(palette.coronaOuter, 0.03),
            withAlpha(palette.coronaOuter, 0.0),
        ],
        locations: [0.0, 0.36, 0.62, 1.0],
        animations: reduceMotion ? [] : [
            {
                id: "corona-breath",
                type: "basic",
                keyPath: "opacity",
                from: 0.78,
                to: 1.0,
                duration: 4.4,
                autoreverses: true,
                repeat: "infinite",
                timing: "easeInOut",
            },
        ],
    };

    const rigAnims = reduceMotion ? [] : [
        {
            id: "reveal",
            type: "group",
            duration: 0.50,
            fillMode: "backwards",
            timing: "easeOut",
            animations: [
                { type: "basic", keyPath: "opacity", from: 0.0, to: 1.0, duration: 0.38 },
                { type: "basic", keyPath: "transform.scale", from: 0.93, to: 1.0, duration: 0.50 },
            ],
        },
        {
            id: "float",
            type: "basic",
            keyPath: "transform.translation.y",
            from: -Math.max(2.5, r * 0.042),
            to: Math.max(2.5, r * 0.042),
            duration: 2.8,
            autoreverses: true,
            repeat: "infinite",
            timing: "easeInOut",
        },
    ];

    const rootLayers = [
        { id: "stars", type: "layer", frame: [0, 0, width, height], sublayers: starLayers },
    ];
    if (shootingStarLayers.length > 0) {
        rootLayers.push({
            id: "shooting-stars",
            type: "layer",
            frame: [0, 0, width, height],
            sublayers: shootingStarLayers,
        });
    }
    rootLayers.push({
        id: "planet-rig",
        type: "layer",
        frame: [0, 0, width, height],
        sublayers: [
            planetAmbient,
            buildRingHalf("ring-back", false),
            planetSphere,
            planetRim,
            planetRimHighlight,
            buildRingHalf("ring-front", true),
        ],
        animations: rigAnims,
    });

    return {
        background: palette.bg,
        layers: rootLayers,
    };
}
