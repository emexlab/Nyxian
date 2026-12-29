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

import UIKit
import QuartzCore
import JavaScriptCore
import ImageIO

enum BootLogoLimits {
    static let maxScriptBytes = 256 * 1024
    static let maxLayers = 128
    static let maxDepth = 8
    static let maxPathCommands = 512
    static let maxTotalPathCommands = 4096
    static let maxAnimationsPerLayer = 16
    static let maxKeyframes = 128
    static let maxDuration: Double = 60.0
    static let maxCoord: Double = 100_000.0
    static let maxRepeatCount: Double = 1000.0
    static let maxImageBytes = 8 * 1024 * 1024
    static let maxImageDimension = 4096
}

struct BootLogoEnvironment: Equatable {
    let width: CGFloat
    let height: CGFloat
    let scale: CGFloat
    let dark: Bool
    let reduceMotion: Bool
    let slot: String

    var dictionary: [String: Any] {
        [
            "width": Double(width),
            "height": Double(height),
            "scale": Double(scale),
            "dark": dark,
            "reduceMotion": reduceMotion,
            "slot": slot,
        ]
    }
}

enum BootLogoError: LocalizedError {
    case scriptMissing(String)
    case scriptTooLarge(Int)
    case scriptReadFailed(String)
    case vmUnavailable
    case jsException(String)
    case invalidEntryPoint
    case invalidScene(String)

    var errorDescription: String? {
        switch self {
        case .scriptMissing(let name): return "boot logo script missing: \(name)"
        case .scriptTooLarge(let size): return "boot logo script exceeds size limit (\(size) bytes)"
        case .scriptReadFailed(let msg): return "boot logo script read failed: \(msg)"
        case .vmUnavailable: return "failed to create JSVirtualMachine"
        case .jsException(let msg): return "boot logo JS exception: \(msg)"
        case .invalidEntryPoint: return "boot logo script must define buildBootScene(env)"
        case .invalidScene(let msg): return "invalid boot logo scene: \(msg)"
        }
    }
}

// MARK: - Validated Scene IR (safe to build off main thread)

struct BootLogoScene {
    let backgroundColor: CGColor
    let scale: CGFloat
    let layers: [BootLogoLayerSpec]
}

final class BootLogoLayerSpec {
    enum Kind {
        case plain
        case shape(ShapeProps)
        case gradient(GradientProps)
        case image(CGImage, CALayerContentsGravity)
        case replicator(ReplicatorProps)
    }

    struct ShapeProps {
        let path: CGPath
        let fillColor: CGColor?
        let fillRule: CAShapeLayerFillRule
        let strokeColor: CGColor?
        let lineWidth: CGFloat
        let lineCap: CAShapeLayerLineCap
        let lineJoin: CAShapeLayerLineJoin
        let miterLimit: CGFloat
        let lineDashPattern: [NSNumber]?
        let lineDashPhase: CGFloat
        let strokeStart: CGFloat
        let strokeEnd: CGFloat
    }

    struct GradientProps {
        let type: CAGradientLayerType
        let colors: [CGColor]
        let locations: [NSNumber]?
        let startPoint: CGPoint
        let endPoint: CGPoint
    }

    struct ReplicatorProps {
        let instanceCount: Int
        let instanceDelay: CFTimeInterval
        let instanceTransform: CATransform3D
        let instanceColor: CGColor?
        let instanceRedOffset: Float
        let instanceGreenOffset: Float
        let instanceBlueOffset: Float
        let instanceAlphaOffset: Float
    }

    let id: String?
    let kind: Kind
    let bounds: CGRect
    let position: CGPoint
    let anchorPoint: CGPoint
    let transform: CATransform3D
    let opacity: Float
    let backgroundColor: CGColor?
    let borderColor: CGColor?
    let borderWidth: CGFloat
    let cornerRadius: CGFloat
    let masksToBounds: Bool
    let shadowColor: CGColor?
    let shadowOpacity: Float
    let shadowOffset: CGSize
    let shadowRadius: CGFloat
    let zPosition: CGFloat
    let isHidden: Bool
    let mask: BootLogoLayerSpec?
    let sublayers: [BootLogoLayerSpec]
    let animations: [BootLogoAnimationSpec]

    init(
        id: String?,
        kind: Kind,
        bounds: CGRect,
        position: CGPoint,
        anchorPoint: CGPoint,
        transform: CATransform3D,
        opacity: Float,
        backgroundColor: CGColor?,
        borderColor: CGColor?,
        borderWidth: CGFloat,
        cornerRadius: CGFloat,
        masksToBounds: Bool,
        shadowColor: CGColor?,
        shadowOpacity: Float,
        shadowOffset: CGSize,
        shadowRadius: CGFloat,
        zPosition: CGFloat,
        isHidden: Bool,
        mask: BootLogoLayerSpec?,
        sublayers: [BootLogoLayerSpec],
        animations: [BootLogoAnimationSpec]
    ) {
        self.id = id
        self.kind = kind
        self.bounds = bounds
        self.position = position
        self.anchorPoint = anchorPoint
        self.transform = transform
        self.opacity = opacity
        self.backgroundColor = backgroundColor
        self.borderColor = borderColor
        self.borderWidth = borderWidth
        self.cornerRadius = cornerRadius
        self.masksToBounds = masksToBounds
        self.shadowColor = shadowColor
        self.shadowOpacity = shadowOpacity
        self.shadowOffset = shadowOffset
        self.shadowRadius = shadowRadius
        self.zPosition = zPosition
        self.isHidden = isHidden
        self.mask = mask
        self.sublayers = sublayers
        self.animations = animations
    }
}

final class BootLogoAnimationSpec {
    enum Kind {
        case basic(keyPath: String, from: Any?, to: Any?, by: Any?)
        case keyframe(
            keyPath: String,
            values: [Any]?,
            path: CGPath?,
            keyTimes: [NSNumber]?,
            timingFunctions: [CAMediaTimingFunction]?,
            calculationMode: CAAnimationCalculationMode,
            rotationMode: CAAnimationRotationMode?
        )
        case spring(
            keyPath: String,
            from: Any?,
            to: Any?,
            mass: CGFloat,
            stiffness: CGFloat,
            damping: CGFloat,
            initialVelocity: CGFloat
        )
        case group([BootLogoAnimationSpec])
    }

    let id: String?
    let kind: Kind
    let duration: CFTimeInterval?
    let beginTimeOffset: CFTimeInterval
    let repeatCount: Float
    let autoreverses: Bool
    let fillMode: CAMediaTimingFillMode
    let isRemovedOnCompletion: Bool
    let timingFunction: CAMediaTimingFunction?

    init(
        id: String?,
        kind: Kind,
        duration: CFTimeInterval?,
        beginTimeOffset: CFTimeInterval,
        repeatCount: Float,
        autoreverses: Bool,
        fillMode: CAMediaTimingFillMode,
        isRemovedOnCompletion: Bool,
        timingFunction: CAMediaTimingFunction?
    ) {
        self.id = id
        self.kind = kind
        self.duration = duration
        self.beginTimeOffset = beginTimeOffset
        self.repeatCount = repeatCount
        self.autoreverses = autoreverses
        self.fillMode = fillMode
        self.isRemovedOnCompletion = isRemovedOnCompletion
        self.timingFunction = timingFunction
    }
}

// MARK: - JSC Evaluator & Validator

enum BootLogoEngine {
    typealias AssetResolver = (String) -> URL?

    private enum KeyPathValueType {
        case scalar
        case point
        case size
        case rect
        case color
        case colorList
        case path
        case transform3D
    }

    private static let allowedKeyPaths: [String: KeyPathValueType] = [
        "opacity": .scalar,
        "position": .point,
        "position.x": .scalar,
        "position.y": .scalar,
        "bounds": .rect,
        "bounds.size": .size,
        "bounds.size.width": .scalar,
        "bounds.size.height": .scalar,
        "transform": .transform3D,
        "transform.rotation": .scalar,
        "transform.rotation.x": .scalar,
        "transform.rotation.y": .scalar,
        "transform.rotation.z": .scalar,
        "transform.scale": .scalar,
        "transform.scale.x": .scalar,
        "transform.scale.y": .scalar,
        "transform.translation.x": .scalar,
        "transform.translation.y": .scalar,
        "strokeStart": .scalar,
        "strokeEnd": .scalar,
        "lineWidth": .scalar,
        "lineDashPhase": .scalar,
        "path": .path,
        "backgroundColor": .color,
        "fillColor": .color,
        "strokeColor": .color,
        "borderColor": .color,
        "borderWidth": .scalar,
        "cornerRadius": .scalar,
        "shadowColor": .color,
        "shadowOpacity": .scalar,
        "shadowRadius": .scalar,
        "shadowOffset": .size,
        "startPoint": .point,
        "endPoint": .point,
        "colors": .colorList,
        "instanceTransform": .transform3D,
    ]

    static func evaluate(
        scriptURL: URL,
        environment: BootLogoEnvironment,
        assetResolver: AssetResolver?
    ) throws -> BootLogoScene {
        let values = try scriptURL.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey, .fileSizeKey])
        guard values.isRegularFile == true, values.isSymbolicLink != true else {
            throw BootLogoError.scriptReadFailed("not a regular file")
        }
        let byteCount = values.fileSize ?? 0
        guard byteCount > 0, byteCount <= BootLogoLimits.maxScriptBytes else {
            throw BootLogoError.scriptTooLarge(byteCount)
        }
        let source: String
        do {
            source = try String(contentsOf: scriptURL, encoding: .utf8)
        } catch {
            throw BootLogoError.scriptReadFailed(error.localizedDescription)
        }
        return try evaluate(source: source, sourceURL: scriptURL, environment: environment, assetResolver: assetResolver)
    }

    static func evaluate(
        source: String,
        sourceURL: URL,
        environment: BootLogoEnvironment,
        assetResolver: AssetResolver?
    ) throws -> BootLogoScene {
        guard let vm = JSVirtualMachine(), let context = JSContext(virtualMachine: vm) else {
            throw BootLogoError.vmUnavailable
        }

        var capturedException: String?
        context.exceptionHandler = { _, exception in
            capturedException = exception?.toString() ?? "unknown JavaScript exception"
        }
        defer { context.exceptionHandler = nil }

        _ = context.evaluateScript(source, withSourceURL: sourceURL)
        if let capturedException {
            throw BootLogoError.jsException(capturedException)
        }

        guard let fn = context.objectForKeyedSubscript("buildBootScene"),
              !fn.isUndefined, !fn.isNull else {
            throw BootLogoError.invalidEntryPoint
        }

        guard let result = fn.call(withArguments: [environment.dictionary]) else {
            throw BootLogoError.jsException(capturedException ?? "buildBootScene returned nil")
        }
        if let capturedException {
            throw BootLogoError.jsException(capturedException)
        }
        guard result.isObject, !result.isArray, !result.isNull,
              let root = result.toDictionary() as? [String: Any] else {
            throw BootLogoError.invalidScene("buildBootScene must return an object")
        }

        var parser = SceneParser(assetResolver: assetResolver)
        return try parser.parseScene(root, environment: environment)
    }

    // MARK: Parser

    private struct SceneParser {
        let assetResolver: AssetResolver?
        var layerCount = 0
        var pathCommandCount = 0

        mutating func parseScene(_ dict: [String: Any], environment: BootLogoEnvironment) throws -> BootLogoScene {
            let defaultBg = UIColor(white: environment.dark ? (18.0 / 255.0) : (236.0 / 255.0), alpha: 1).cgColor
            let background = (dict["background"] as? String).flatMap(parseColor) ?? defaultBg

            let rawLayers = dict["layers"] as? [Any] ?? []
            var layers: [BootLogoLayerSpec] = []
            layers.reserveCapacity(min(rawLayers.count, BootLogoLimits.maxLayers))
            for item in rawLayers {
                guard let layerDict = item as? [String: Any] else {
                    throw BootLogoError.invalidScene("layer entry must be an object")
                }
                layers.append(try parseLayer(layerDict, depth: 0, environment: environment))
            }
            return BootLogoScene(backgroundColor: background, scale: environment.scale, layers: layers)
        }

        mutating func parseLayer(
            _ dict: [String: Any],
            depth: Int,
            environment: BootLogoEnvironment
        ) throws -> BootLogoLayerSpec {
            guard depth <= BootLogoLimits.maxDepth else {
                throw BootLogoError.invalidScene("layer nesting exceeds \(BootLogoLimits.maxDepth)")
            }
            layerCount += 1
            guard layerCount <= BootLogoLimits.maxLayers else {
                throw BootLogoError.invalidScene("layer count exceeds \(BootLogoLimits.maxLayers)")
            }

            let id = dict["id"] as? String
            let type = (dict["type"] as? String) ?? "layer"

            let anchorPoint = parsePoint(dict["anchor"]) ?? CGPoint(x: 0.5, y: 0.5)
            let bounds: CGRect
            let position: CGPoint

            if let frame = parseRect(dict["frame"]) {
                bounds = CGRect(x: 0, y: 0, width: max(0, frame.width), height: max(0, frame.height))
                position = CGPoint(
                    x: frame.origin.x + bounds.width * anchorPoint.x,
                    y: frame.origin.y + bounds.height * anchorPoint.y
                )
            } else {
                let size = parseSize(dict["size"]) ?? CGSize(width: environment.width, height: environment.height)
                bounds = CGRect(x: 0, y: 0, width: max(0, size.width), height: max(0, size.height))
                position = parsePoint(dict["position"]) ?? CGPoint(x: bounds.width * anchorPoint.x, y: bounds.height * anchorPoint.y)
            }

            let transform = parseTransform3D(dict["transform"]) ?? CATransform3DIdentity
            let opacity = Float(clamp(finiteDouble(dict["opacity"]) ?? 1.0, min: 0.0, max: 1.0))
            let backgroundColor = (dict["backgroundColor"] as? String).flatMap(parseColor)
            let borderColor = (dict["borderColor"] as? String).flatMap(parseColor)
            let borderWidth = CGFloat(clamp(finiteDouble(dict["borderWidth"]) ?? 0.0, min: 0.0, max: 512.0))
            let cornerRadius = CGFloat(clamp(finiteDouble(dict["cornerRadius"]) ?? 0.0, min: 0.0, max: 4096.0))
            let masksToBounds = boolValue(dict["masksToBounds"]) ?? false
            let shadowColor = (dict["shadowColor"] as? String).flatMap(parseColor)
            let shadowOpacity = Float(clamp(finiteDouble(dict["shadowOpacity"]) ?? 0.0, min: 0.0, max: 1.0))
            let shadowOffset = parseSize(dict["shadowOffset"]) ?? CGSize(width: 0, height: -3)
            let shadowRadius = CGFloat(clamp(finiteDouble(dict["shadowRadius"]) ?? 0.0, min: 0.0, max: 256.0))
            let zPosition = CGFloat(clamp(finiteDouble(dict["zPosition"]) ?? 0.0, min: -10_000.0, max: 10_000.0))
            let isHidden = boolValue(dict["hidden"]) ?? false

            let kind: BootLogoLayerSpec.Kind
            switch type {
            case "layer":
                kind = .plain

            case "shape":
                guard let rawPath = dict["path"] as? [Any] else {
                    throw BootLogoError.invalidScene("shape layer requires path commands array")
                }
                let path = try parsePath(rawPath)
                // CAShapeLayer defaults fillColor to opaque black; nil prevents unintended fills on stroked paths.
                let fillColor: CGColor?
                if let rawFill = dict["fill"] as? String {
                    fillColor = parseColor(rawFill)
                } else {
                    fillColor = nil
                }
                let strokeColor = (dict["stroke"] as? String).flatMap(parseColor)
                let lineWidth = CGFloat(clamp(finiteDouble(dict["lineWidth"]) ?? 1.0, min: 0.0, max: 512.0))
                let fillRule: CAShapeLayerFillRule = (dict["fillRule"] as? String) == "evenOdd" ? .evenOdd : .nonZero
                let lineCap = parseLineCap(dict["lineCap"] as? String)
                let lineJoin = parseLineJoin(dict["lineJoin"] as? String)
                let miterLimit = CGFloat(clamp(finiteDouble(dict["miterLimit"]) ?? 10.0, min: 0.0, max: 100.0))
                let dash = (dict["lineDash"] as? [Any])?.compactMap(finiteDouble).prefix(32).map { NSNumber(value: max(0, $0)) }
                let dashPhase = CGFloat(finiteDouble(dict["lineDashPhase"]) ?? 0.0)
                let strokeStart = CGFloat(clamp(finiteDouble(dict["strokeStart"]) ?? 0.0, min: 0.0, max: 1.0))
                let strokeEnd = CGFloat(clamp(finiteDouble(dict["strokeEnd"]) ?? 1.0, min: 0.0, max: 1.0))
                kind = .shape(.init(
                    path: path,
                    fillColor: fillColor,
                    fillRule: fillRule,
                    strokeColor: strokeColor,
                    lineWidth: lineWidth,
                    lineCap: lineCap,
                    lineJoin: lineJoin,
                    miterLimit: miterLimit,
                    lineDashPattern: dash?.isEmpty == false ? dash : nil,
                    lineDashPhase: dashPhase,
                    strokeStart: strokeStart,
                    strokeEnd: strokeEnd
                ))

            case "gradient":
                guard let rawColors = dict["colors"] as? [Any] else {
                    throw BootLogoError.invalidScene("gradient layer requires colors array")
                }
                let colors = rawColors.compactMap { ($0 as? String).flatMap(parseColor) }
                guard colors.count >= 2 else {
                    throw BootLogoError.invalidScene("gradient layer requires at least 2 valid colors")
                }
                let gradType: CAGradientLayerType
                switch dict["gradientType"] as? String {
                case "radial": gradType = .radial
                case "conic": gradType = .conic
                default: gradType = .axial
                }
                let locations = (dict["locations"] as? [Any])?.compactMap(finiteDouble).map { NSNumber(value: clamp($0, min: 0.0, max: 1.0)) }
                let startPoint = parsePoint(dict["start"]) ?? CGPoint(x: 0.5, y: 0.0)
                let endPoint = parsePoint(dict["end"]) ?? CGPoint(x: 0.5, y: 1.0)
                kind = .gradient(.init(
                    type: gradType,
                    colors: colors,
                    locations: locations?.count == colors.count ? locations : nil,
                    startPoint: startPoint,
                    endPoint: endPoint
                ))

            case "image":
                guard let relPath = dict["src"] as? String,
                      !relPath.isEmpty,
                      !relPath.hasPrefix("/"),
                      let url = assetResolver?(relPath),
                      let cgImage = loadSafeImage(at: url) else {
                    throw BootLogoError.invalidScene("image asset missing, blocked, or invalid: \(dict["src"] as? String ?? "<nil>")")
                }
                kind = .image(cgImage, parseContentsGravity(dict["gravity"] as? String))

            case "replicator":
                let count = Int(clamp(finiteDouble(dict["instanceCount"]) ?? 1.0, min: 1.0, max: 64.0))
                let delay = clamp(finiteDouble(dict["instanceDelay"]) ?? 0.0, min: 0.0, max: BootLogoLimits.maxDuration)
                let instTransform = parseTransform3D(dict["instanceTransform"]) ?? CATransform3DIdentity
                let instColor = (dict["instanceColor"] as? String).flatMap(parseColor)
                let rOff = Float(clamp(finiteDouble(dict["redOffset"]) ?? 0.0, min: -1.0, max: 1.0))
                let gOff = Float(clamp(finiteDouble(dict["greenOffset"]) ?? 0.0, min: -1.0, max: 1.0))
                let bOff = Float(clamp(finiteDouble(dict["blueOffset"]) ?? 0.0, min: -1.0, max: 1.0))
                let aOff = Float(clamp(finiteDouble(dict["alphaOffset"]) ?? 0.0, min: -1.0, max: 1.0))
                kind = .replicator(.init(
                    instanceCount: count,
                    instanceDelay: delay,
                    instanceTransform: instTransform,
                    instanceColor: instColor,
                    instanceRedOffset: rOff,
                    instanceGreenOffset: gOff,
                    instanceBlueOffset: bOff,
                    instanceAlphaOffset: aOff
                ))

            default:
                throw BootLogoError.invalidScene("unsupported layer type: \(type)")
            }

            let mask: BootLogoLayerSpec?
            if let maskDict = dict["mask"] as? [String: Any] {
                mask = try parseLayer(maskDict, depth: depth + 1, environment: environment)
            } else {
                mask = nil
            }

            var sublayers: [BootLogoLayerSpec] = []
            if let rawSubs = dict["sublayers"] as? [Any] {
                for sub in rawSubs {
                    guard let subDict = sub as? [String: Any] else {
                        throw BootLogoError.invalidScene("sublayer entry must be an object")
                    }
                    sublayers.append(try parseLayer(subDict, depth: depth + 1, environment: environment))
                }
            }

            var animations: [BootLogoAnimationSpec] = []
            if let rawAnims = dict["animations"] as? [Any] {
                guard rawAnims.count <= BootLogoLimits.maxAnimationsPerLayer else {
                    throw BootLogoError.invalidScene("animations per layer exceeds \(BootLogoLimits.maxAnimationsPerLayer)")
                }
                for animItem in rawAnims {
                    guard let animDict = animItem as? [String: Any] else {
                        throw BootLogoError.invalidScene("animation entry must be an object")
                    }
                    animations.append(try parseAnimation(animDict, depth: 0))
                }
            }

            return BootLogoLayerSpec(
                id: id,
                kind: kind,
                bounds: bounds,
                position: position,
                anchorPoint: anchorPoint,
                transform: transform,
                opacity: opacity,
                backgroundColor: backgroundColor,
                borderColor: borderColor,
                borderWidth: borderWidth,
                cornerRadius: cornerRadius,
                masksToBounds: masksToBounds,
                shadowColor: shadowColor,
                shadowOpacity: shadowOpacity,
                shadowOffset: shadowOffset,
                shadowRadius: shadowRadius,
                zPosition: zPosition,
                isHidden: isHidden,
                mask: mask,
                sublayers: sublayers,
                animations: animations
            )
        }

        mutating func parsePath(_ commands: [Any]) throws -> CGPath {
            guard commands.count <= BootLogoLimits.maxPathCommands else {
                throw BootLogoError.invalidScene("path exceeds \(BootLogoLimits.maxPathCommands) commands")
            }
            let path = CGMutablePath()
            for item in commands {
                pathCommandCount += 1
                guard pathCommandCount <= BootLogoLimits.maxTotalPathCommands else {
                    throw BootLogoError.invalidScene("total path commands exceed \(BootLogoLimits.maxTotalPathCommands)")
                }
                guard let cmd = item as? [Any], let op = cmd.first as? String else {
                    throw BootLogoError.invalidScene("path command must be an array starting with opcode")
                }
                switch op {
                case "M":
                    guard cmd.count == 3, let x = coord(cmd[1]), let y = coord(cmd[2]) else {
                        throw BootLogoError.invalidScene("M expects [\"M\", x, y]")
                    }
                    path.move(to: CGPoint(x: x, y: y))
                case "L":
                    guard cmd.count == 3, let x = coord(cmd[1]), let y = coord(cmd[2]) else {
                        throw BootLogoError.invalidScene("L expects [\"L\", x, y]")
                    }
                    path.addLine(to: CGPoint(x: x, y: y))
                case "Q":
                    guard cmd.count == 5,
                          let cx = coord(cmd[1]), let cy = coord(cmd[2]),
                          let x = coord(cmd[3]), let y = coord(cmd[4]) else {
                        throw BootLogoError.invalidScene("Q expects [\"Q\", cx, cy, x, y]")
                    }
                    path.addQuadCurve(to: CGPoint(x: x, y: y), control: CGPoint(x: cx, y: cy))
                case "C":
                    guard cmd.count == 7,
                          let c1x = coord(cmd[1]), let c1y = coord(cmd[2]),
                          let c2x = coord(cmd[3]), let c2y = coord(cmd[4]),
                          let x = coord(cmd[5]), let y = coord(cmd[6]) else {
                        throw BootLogoError.invalidScene("C expects [\"C\", c1x, c1y, c2x, c2y, x, y]")
                    }
                    path.addCurve(
                        to: CGPoint(x: x, y: y),
                        control1: CGPoint(x: c1x, y: c1y),
                        control2: CGPoint(x: c2x, y: c2y)
                    )
                case "A":
                    guard (cmd.count == 6 || cmd.count == 7),
                          let cx = coord(cmd[1]), let cy = coord(cmd[2]),
                          let r = coord(cmd[3]), r >= 0,
                          let start = finiteDouble(cmd[4]),
                          let end = finiteDouble(cmd[5]) else {
                        throw BootLogoError.invalidScene("A expects [\"A\", cx, cy, r, start, end, clockwise?]")
                    }
                    let cw = cmd.count == 7 ? (boolValue(cmd[6]) ?? false) : false
                    path.addArc(
                        center: CGPoint(x: cx, y: cy),
                        radius: r,
                        startAngle: CGFloat(start),
                        endAngle: CGFloat(end),
                        clockwise: cw
                    )
                case "E":
                    guard cmd.count == 5,
                          let x = coord(cmd[1]), let y = coord(cmd[2]),
                          let w = coord(cmd[3]), let h = coord(cmd[4]) else {
                        throw BootLogoError.invalidScene("E expects [\"E\", x, y, w, h]")
                    }
                    path.addEllipse(in: CGRect(x: x, y: y, width: max(0, w), height: max(0, h)))
                case "R":
                    guard (cmd.count == 5 || cmd.count == 7),
                          let x = coord(cmd[1]), let y = coord(cmd[2]),
                          let w = coord(cmd[3]), let h = coord(cmd[4]) else {
                        throw BootLogoError.invalidScene("R expects [\"R\", x, y, w, h, rx?, ry?]")
                    }
                    let rect = CGRect(x: x, y: y, width: max(0, w), height: max(0, h))
                    if cmd.count == 7, let rx = coord(cmd[5]), let ry = coord(cmd[6]) {
                        path.addRoundedRect(
                            in: rect,
                            cornerWidth: clamp(rx, min: 0, max: rect.width * 0.5),
                            cornerHeight: clamp(ry, min: 0, max: rect.height * 0.5)
                        )
                    } else {
                        path.addRect(rect)
                    }
                case "Z":
                    path.closeSubpath()
                default:
                    throw BootLogoError.invalidScene("unknown path opcode: \(op)")
                }
            }
            return path
        }

        mutating func parseAnimation(_ dict: [String: Any], depth: Int) throws -> BootLogoAnimationSpec {
            guard depth <= 4 else {
                throw BootLogoError.invalidScene("animation group nesting too deep")
            }
            let id = dict["id"] as? String
            let type = (dict["type"] as? String) ?? "basic"
            let duration: CFTimeInterval?
            if let rawDur = dict["duration"] {
                guard let d = finiteDouble(rawDur), d >= 0, d <= BootLogoLimits.maxDuration else {
                    throw BootLogoError.invalidScene("invalid animation duration")
                }
                duration = d
            } else {
                duration = nil
            }
            let beginOffset = clamp(finiteDouble(dict["beginTime"]) ?? 0.0, min: 0.0, max: BootLogoLimits.maxDuration)
            let repeatCount: Float
            if (dict["repeat"] as? String) == "infinite" {
                repeatCount = .infinity
            } else {
                repeatCount = Float(clamp(finiteDouble(dict["repeat"]) ?? 1.0, min: 0.0, max: BootLogoLimits.maxRepeatCount))
            }
            let autoreverses = boolValue(dict["autoreverses"]) ?? false
            let fillMode = parseFillMode(dict["fillMode"] as? String)
            let removeOnCompletion = boolValue(dict["removeOnCompletion"]) ?? !(fillMode == .forwards || fillMode == .both)
            let timing = parseTimingFunction(dict["timing"])

            let kind: BootLogoAnimationSpec.Kind
            switch type {
            case "group":
                guard let children = dict["animations"] as? [Any], !children.isEmpty,
                      children.count <= BootLogoLimits.maxAnimationsPerLayer else {
                    throw BootLogoError.invalidScene("group animation requires non-empty animations array")
                }
                var parsed: [BootLogoAnimationSpec] = []
                for child in children {
                    guard let childDict = child as? [String: Any] else {
                        throw BootLogoError.invalidScene("group child must be an object")
                    }
                    parsed.append(try parseAnimation(childDict, depth: depth + 1))
                }
                kind = .group(parsed)

            case "basic":
                guard let keyPath = dict["keyPath"] as? String,
                      let expected = allowedKeyPaths[keyPath] else {
                    throw BootLogoError.invalidScene("disallowed or missing keyPath: \(dict["keyPath"] as? String ?? "<nil>")")
                }
                let from = try dict["from"].map { try convertAnimationValue($0, as: expected) }
                let to = try dict["to"].map { try convertAnimationValue($0, as: expected) }
                let by = try dict["by"].map { try convertAnimationValue($0, as: expected) }
                kind = .basic(keyPath: keyPath, from: from, to: to, by: by)

            case "keyframe":
                guard let keyPath = dict["keyPath"] as? String,
                      let expected = allowedKeyPaths[keyPath] else {
                    throw BootLogoError.invalidScene("disallowed or missing keyPath: \(dict["keyPath"] as? String ?? "<nil>")")
                }
                var path: CGPath?
                var values: [Any]?
                if let rawPath = dict["path"] as? [Any], expected == .point {
                    path = try parsePath(rawPath)
                } else if let rawValues = dict["values"] as? [Any], !rawValues.isEmpty {
                    guard rawValues.count <= BootLogoLimits.maxKeyframes else {
                        throw BootLogoError.invalidScene("keyframe count exceeds \(BootLogoLimits.maxKeyframes)")
                    }
                    values = try rawValues.map { try convertAnimationValue($0, as: expected) }
                } else {
                    throw BootLogoError.invalidScene("keyframe animation requires values (or path for point keyPaths)")
                }

                let keyTimes: [NSNumber]?
                if let rawTimes = dict["keyTimes"] as? [Any] {
                    let parsed = rawTimes.compactMap(finiteDouble)
                    guard parsed.count == rawTimes.count,
                          parsed.allSatisfy({ $0 >= 0.0 && $0 <= 1.0 }),
                          zip(parsed, parsed.dropFirst()).allSatisfy({ $0 <= $1 }),
                          (values == nil || parsed.count == values?.count) else {
                        throw BootLogoError.invalidScene("invalid keyTimes array")
                    }
                    keyTimes = parsed.map { NSNumber(value: $0) }
                } else {
                    keyTimes = nil
                }

                let timingFunctions: [CAMediaTimingFunction]?
                if let rawTimings = dict["timings"] as? [Any] {
                    let parsed = rawTimings.compactMap(parseTimingFunction)
                    guard parsed.count == rawTimings.count else {
                        throw BootLogoError.invalidScene("invalid timings array")
                    }
                    timingFunctions = parsed
                } else {
                    timingFunctions = nil
                }

                kind = .keyframe(
                    keyPath: keyPath,
                    values: values,
                    path: path,
                    keyTimes: keyTimes,
                    timingFunctions: timingFunctions,
                    calculationMode: parseCalculationMode(dict["calculationMode"] as? String),
                    rotationMode: parseRotationMode(dict["rotationMode"] as? String)
                )

            case "spring":
                guard let keyPath = dict["keyPath"] as? String,
                      let expected = allowedKeyPaths[keyPath] else {
                    throw BootLogoError.invalidScene("disallowed or missing keyPath: \(dict["keyPath"] as? String ?? "<nil>")")
                }
                let from = try dict["from"].map { try convertAnimationValue($0, as: expected) }
                let to = try dict["to"].map { try convertAnimationValue($0, as: expected) }
                let mass = CGFloat(clamp(finiteDouble(dict["mass"]) ?? 1.0, min: 0.01, max: 100.0))
                let stiffness = CGFloat(clamp(finiteDouble(dict["stiffness"]) ?? 100.0, min: 0.1, max: 10_000.0))
                let damping = CGFloat(clamp(finiteDouble(dict["damping"]) ?? 10.0, min: 0.0, max: 1_000.0))
                let velocity = CGFloat(clamp(finiteDouble(dict["initialVelocity"]) ?? 0.0, min: -100.0, max: 100.0))
                kind = .spring(
                    keyPath: keyPath,
                    from: from,
                    to: to,
                    mass: mass,
                    stiffness: stiffness,
                    damping: damping,
                    initialVelocity: velocity
                )

            default:
                throw BootLogoError.invalidScene("unsupported animation type: \(type)")
            }

            return BootLogoAnimationSpec(
                id: id,
                kind: kind,
                duration: duration,
                beginTimeOffset: beginOffset,
                repeatCount: repeatCount,
                autoreverses: autoreverses,
                fillMode: fillMode,
                isRemovedOnCompletion: removeOnCompletion,
                timingFunction: timing
            )
        }

        mutating func convertAnimationValue(_ raw: Any, as expected: KeyPathValueType) throws -> Any {
            switch expected {
            case .scalar:
                guard let v = finiteDouble(raw) else {
                    throw BootLogoError.invalidScene("expected finite scalar animation value")
                }
                return NSNumber(value: v)
            case .point:
                guard let pt = parsePoint(raw) else {
                    throw BootLogoError.invalidScene("expected [x, y] point animation value")
                }
                return NSValue(cgPoint: pt)
            case .size:
                guard let sz = parseSize(raw) else {
                    throw BootLogoError.invalidScene("expected [w, h] size animation value")
                }
                return NSValue(cgSize: sz)
            case .rect:
                guard let rc = parseRect(raw) else {
                    throw BootLogoError.invalidScene("expected [x, y, w, h] rect animation value")
                }
                return NSValue(cgRect: rc)
            case .color:
                guard let hex = raw as? String, let color = parseColor(hex) else {
                    throw BootLogoError.invalidScene("expected color string animation value")
                }
                return color
            case .colorList:
                guard let list = raw as? [Any] else {
                    throw BootLogoError.invalidScene("expected color array animation value")
                }
                let colors = list.compactMap { ($0 as? String).flatMap(parseColor) }
                guard colors.count >= 2 else {
                    throw BootLogoError.invalidScene("colors animation requires at least 2 valid colors")
                }
                return colors
            case .path:
                guard let cmds = raw as? [Any] else {
                    throw BootLogoError.invalidScene("expected path commands array for path animation")
                }
                return try parsePath(cmds)
            case .transform3D:
                guard let t = parseTransform3D(raw) else {
                    throw BootLogoError.invalidScene("expected transform object or 16-element matrix")
                }
                return NSValue(caTransform3D: t)
            }
        }
    }

    // MARK: Strict Value Helpers

    private static func finiteDouble(_ raw: Any?) -> Double? {
        guard let num = raw as? NSNumber,
              CFGetTypeID(num) != CFBooleanGetTypeID() else {
            return nil
        }
        let value = num.doubleValue
        return value.isFinite ? value : nil
    }

    private static func coord(_ raw: Any?) -> CGFloat? {
        guard let v = finiteDouble(raw), abs(v) <= BootLogoLimits.maxCoord else {
            return nil
        }
        return CGFloat(v)
    }

    private static func boolValue(_ raw: Any?) -> Bool? {
        guard let num = raw as? NSNumber,
              CFGetTypeID(num) == CFBooleanGetTypeID() else {
            return nil
        }
        return num.boolValue
    }

    private static func clamp<T: Comparable>(_ v: T, min lo: T, max hi: T) -> T {
        Swift.max(lo, Swift.min(hi, v))
    }

    private static func parsePoint(_ raw: Any?) -> CGPoint? {
        guard let arr = raw as? [Any], arr.count == 2,
              let x = coord(arr[0]), let y = coord(arr[1]) else {
            return nil
        }
        return CGPoint(x: x, y: y)
    }

    private static func parseSize(_ raw: Any?) -> CGSize? {
        guard let arr = raw as? [Any], arr.count == 2,
              let w = coord(arr[0]), let h = coord(arr[1]) else {
            return nil
        }
        return CGSize(width: w, height: h)
    }

    private static func parseRect(_ raw: Any?) -> CGRect? {
        guard let arr = raw as? [Any], arr.count == 4,
              let x = coord(arr[0]), let y = coord(arr[1]),
              let w = coord(arr[2]), let h = coord(arr[3]) else {
            return nil
        }
        return CGRect(x: x, y: y, width: w, height: h)
    }

    private static func parseTransform3D(_ raw: Any?) -> CATransform3D? {
        if let arr = raw as? [Any], arr.count == 16 {
            let m = arr.compactMap(finiteDouble)
            guard m.count == 16 else { return nil }
            return CATransform3D(
                m11: CGFloat(m[0]),  m12: CGFloat(m[1]),  m13: CGFloat(m[2]),  m14: CGFloat(m[3]),
                m21: CGFloat(m[4]),  m22: CGFloat(m[5]),  m23: CGFloat(m[6]),  m24: CGFloat(m[7]),
                m31: CGFloat(m[8]),  m32: CGFloat(m[9]),  m33: CGFloat(m[10]), m34: CGFloat(m[11]),
                m41: CGFloat(m[12]), m42: CGFloat(m[13]), m43: CGFloat(m[14]), m44: CGFloat(m[15])
            )
        }
        guard let dict = raw as? [String: Any] else { return nil }
        var t = CATransform3DIdentity
        if let perspective = finiteDouble(dict["perspective"]), abs(perspective) > 1.0 {
            t.m34 = CGFloat(-1.0 / perspective)
        }
        let tx = CGFloat(finiteDouble(dict["tx"]) ?? 0.0)
        let ty = CGFloat(finiteDouble(dict["ty"]) ?? 0.0)
        let tz = CGFloat(finiteDouble(dict["tz"]) ?? 0.0)
        if tx != 0 || ty != 0 || tz != 0 {
            t = CATransform3DTranslate(t, tx, ty, tz)
        }
        if let rx = finiteDouble(dict["rx"]), rx != 0 {
            t = CATransform3DRotate(t, CGFloat(rx), 1, 0, 0)
        }
        if let ry = finiteDouble(dict["ry"]), ry != 0 {
            t = CATransform3DRotate(t, CGFloat(ry), 0, 1, 0)
        }
        if let rz = finiteDouble(dict["rz"]), rz != 0 {
            t = CATransform3DRotate(t, CGFloat(rz), 0, 0, 1)
        }
        let sx = CGFloat(finiteDouble(dict["sx"]) ?? 1.0)
        let sy = CGFloat(finiteDouble(dict["sy"]) ?? 1.0)
        let sz = CGFloat(finiteDouble(dict["sz"]) ?? 1.0)
        if sx != 1 || sy != 1 || sz != 1 {
            t = CATransform3DScale(t, sx, sy, sz)
        }
        return t
    }

    /// Supports #RGB, #RRGGBB, #RRGGBBAA (CSS order), "transparent", and "clear".
    private static func parseColor(_ raw: String) -> CGColor? {
        let trimmed = raw.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()
        if trimmed == "transparent" || trimmed == "clear" {
            return UIColor.clear.cgColor
        }
        guard trimmed.hasPrefix("#") else { return nil }
        let hex = String(trimmed.dropFirst())
        guard let value = UInt64(hex, radix: 16) else { return nil }
        let r, g, b, a: CGFloat
        switch hex.count {
        case 3:
            r = CGFloat((value >> 8) & 0xF) / 15.0
            g = CGFloat((value >> 4) & 0xF) / 15.0
            b = CGFloat(value & 0xF) / 15.0
            a = 1.0
        case 6:
            r = CGFloat((value >> 16) & 0xFF) / 255.0
            g = CGFloat((value >> 8) & 0xFF) / 255.0
            b = CGFloat(value & 0xFF) / 255.0
            a = 1.0
        case 8:
            r = CGFloat((value >> 24) & 0xFF) / 255.0
            g = CGFloat((value >> 16) & 0xFF) / 255.0
            b = CGFloat((value >> 8) & 0xFF) / 255.0
            a = CGFloat(value & 0xFF) / 255.0
        default:
            return nil
        }
        return UIColor(red: r, green: g, blue: b, alpha: a).cgColor
    }

    private static func parseLineCap(_ raw: String?) -> CAShapeLayerLineCap {
        switch raw {
        case "round": return .round
        case "square": return .square
        default: return .butt
        }
    }

    private static func parseLineJoin(_ raw: String?) -> CAShapeLayerLineJoin {
        switch raw {
        case "round": return .round
        case "bevel": return .bevel
        default: return .miter
        }
    }

    private static func parseFillMode(_ raw: String?) -> CAMediaTimingFillMode {
        switch raw {
        case "forwards": return .forwards
        case "backwards": return .backwards
        case "both": return .both
        default: return .removed
        }
    }

    private static func parseCalculationMode(_ raw: String?) -> CAAnimationCalculationMode {
        switch raw {
        case "discrete": return .discrete
        case "paced": return .paced
        case "cubic": return .cubic
        case "cubicPaced": return .cubicPaced
        default: return .linear
        }
    }

    private static func parseRotationMode(_ raw: String?) -> CAAnimationRotationMode? {
        switch raw {
        case "auto": return .rotateAuto
        case "autoReverse": return .rotateAutoReverse
        default: return nil
        }
    }

    private static func parseTimingFunction(_ raw: Any?) -> CAMediaTimingFunction? {
        if let name = raw as? String {
            switch name {
            case "linear": return CAMediaTimingFunction(name: .linear)
            case "easeIn": return CAMediaTimingFunction(name: .easeIn)
            case "easeOut": return CAMediaTimingFunction(name: .easeOut)
            case "easeInOut": return CAMediaTimingFunction(name: .easeInEaseOut)
            case "default": return CAMediaTimingFunction(name: .default)
            default: return nil
            }
        }
        if let pts = raw as? [Any], pts.count == 4,
           let c1x = finiteDouble(pts[0]), let c1y = finiteDouble(pts[1]),
           let c2x = finiteDouble(pts[2]), let c2y = finiteDouble(pts[3]) {
            return CAMediaTimingFunction(
                controlPoints: Float(clamp(c1x, min: 0, max: 1)),
                Float(clamp(c1y, min: -2, max: 3)),
                Float(clamp(c2x, min: 0, max: 1)),
                Float(clamp(c2y, min: -2, max: 3))
            )
        }
        return nil
    }

    private static func parseContentsGravity(_ raw: String?) -> CALayerContentsGravity {
        switch raw {
        case "resize": return .resize
        case "resizeAspectFill": return .resizeAspectFill
        case "center": return .center
        case "top": return .top
        case "bottom": return .bottom
        case "left": return .left
        case "right": return .right
        case "topLeft": return .topLeft
        case "topRight": return .topRight
        case "bottomLeft": return .bottomLeft
        case "bottomRight": return .bottomRight
        default: return .resizeAspect
        }
    }

    private static func loadSafeImage(at url: URL) -> CGImage? {
        guard let values = try? url.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey, .fileSizeKey]),
              values.isRegularFile == true,
              values.isSymbolicLink != true,
              let size = values.fileSize, size > 0, size <= BootLogoLimits.maxImageBytes else {
            return nil
        }
        let options = [kCGImageSourceShouldCache: false] as CFDictionary
        guard let source = CGImageSourceCreateWithURL(url as CFURL, options),
              let props = CGImageSourceCopyPropertiesAtIndex(source, 0, options) as? [CFString: Any],
              let w = props[kCGImagePropertyPixelWidth] as? Int,
              let h = props[kCGImagePropertyPixelHeight] as? Int,
              w > 0, h > 0,
              w <= BootLogoLimits.maxImageDimension,
              h <= BootLogoLimits.maxImageDimension else {
            return nil
        }
        return CGImageSourceCreateImageAtIndex(source, 0, options)
    }

    // MARK: Core Animation Materializer (main thread only)

    @MainActor
    static func makeLayerTree(from scene: BootLogoScene, bounds: CGRect) -> CALayer {
        let root = CALayer()
        root.frame = bounds
        root.contentsScale = scene.scale
        root.backgroundColor = scene.backgroundColor
        root.masksToBounds = true
        let startTime = CACurrentMediaTime()
        for spec in scene.layers {
            root.addSublayer(buildLayer(spec, scale: scene.scale, startTime: startTime))
        }
        return root
    }

    @MainActor
    private static func buildLayer(_ spec: BootLogoLayerSpec, scale: CGFloat, startTime: CFTimeInterval) -> CALayer {
        let layer: CALayer
        switch spec.kind {
        case .plain:
            layer = CALayer()
        case .shape(let p):
            let s = CAShapeLayer()
            s.path = p.path
            s.fillColor = p.fillColor
            s.fillRule = p.fillRule
            s.strokeColor = p.strokeColor
            s.lineWidth = p.lineWidth
            s.lineCap = p.lineCap
            s.lineJoin = p.lineJoin
            s.miterLimit = p.miterLimit
            s.lineDashPattern = p.lineDashPattern
            s.lineDashPhase = p.lineDashPhase
            s.strokeStart = p.strokeStart
            s.strokeEnd = p.strokeEnd
            layer = s
        case .gradient(let g):
            let gr = CAGradientLayer()
            gr.type = g.type
            gr.colors = g.colors
            gr.locations = g.locations
            gr.startPoint = g.startPoint
            gr.endPoint = g.endPoint
            layer = gr
        case .image(let cgImage, let gravity):
            let img = CALayer()
            img.contents = cgImage
            img.contentsGravity = gravity
            layer = img
        case .replicator(let r):
            let rep = CAReplicatorLayer()
            rep.instanceCount = r.instanceCount
            rep.instanceDelay = r.instanceDelay
            rep.instanceTransform = r.instanceTransform
            rep.instanceColor = r.instanceColor
            rep.instanceRedOffset = r.instanceRedOffset
            rep.instanceGreenOffset = r.instanceGreenOffset
            rep.instanceBlueOffset = r.instanceBlueOffset
            rep.instanceAlphaOffset = r.instanceAlphaOffset
            layer = rep
        }

        layer.name = spec.id
        layer.contentsScale = scale
        layer.anchorPoint = spec.anchorPoint
        layer.bounds = spec.bounds
        layer.position = spec.position
        layer.transform = spec.transform
        layer.opacity = spec.opacity
        layer.backgroundColor = spec.backgroundColor
        layer.borderColor = spec.borderColor
        layer.borderWidth = spec.borderWidth
        layer.cornerRadius = spec.cornerRadius
        layer.masksToBounds = spec.masksToBounds
        layer.shadowColor = spec.shadowColor
        layer.shadowOpacity = spec.shadowOpacity
        layer.shadowOffset = spec.shadowOffset
        layer.shadowRadius = spec.shadowRadius
        layer.zPosition = spec.zPosition
        layer.isHidden = spec.isHidden

        if let mask = spec.mask {
            layer.mask = buildLayer(mask, scale: scale, startTime: startTime)
        }
        for sub in spec.sublayers {
            layer.addSublayer(buildLayer(sub, scale: scale, startTime: startTime))
        }
        for (idx, animSpec) in spec.animations.enumerated() {
            let animation = buildAnimation(animSpec, baseTime: startTime)
            layer.add(animation, forKey: animSpec.id ?? "bootlogo.anim.\(idx)")
        }
        return layer
    }

    private static func buildAnimation(_ spec: BootLogoAnimationSpec, baseTime: CFTimeInterval) -> CAAnimation {
        let animation: CAAnimation
        switch spec.kind {
        case .basic(let keyPath, let from, let to, let by):
            let a = CABasicAnimation(keyPath: keyPath)
            a.fromValue = from
            a.toValue = to
            a.byValue = by
            a.duration = spec.duration ?? 0.3
            animation = a
        case .keyframe(let keyPath, let values, let path, let keyTimes, let timings, let calcMode, let rotMode):
            let a = CAKeyframeAnimation(keyPath: keyPath)
            a.values = values
            a.path = path
            a.keyTimes = keyTimes
            a.timingFunctions = timings
            a.calculationMode = calcMode
            a.rotationMode = rotMode
            a.duration = spec.duration ?? 1.0
            animation = a
        case .spring(let keyPath, let from, let to, let mass, let stiffness, let damping, let velocity):
            let a = CASpringAnimation(keyPath: keyPath)
            a.fromValue = from
            a.toValue = to
            a.mass = mass
            a.stiffness = stiffness
            a.damping = damping
            a.initialVelocity = velocity
            a.duration = spec.duration ?? a.settlingDuration
            animation = a
        case .group(let children):
            let g = CAAnimationGroup()
            let built = children.map { buildAnimation($0, baseTime: 0) }
            g.animations = built
            g.duration = spec.duration ?? (built.map { $0.beginTime + $0.duration }.max() ?? 0.3)
            animation = g
        }
        animation.beginTime = baseTime + spec.beginTimeOffset
        animation.repeatCount = spec.repeatCount
        animation.autoreverses = spec.autoreverses
        animation.fillMode = spec.fillMode
        animation.isRemovedOnCompletion = spec.isRemovedOnCompletion
        animation.timingFunction = spec.timingFunction
        return animation
    }
}

// MARK: - Slot / Shared Loader

enum BootLogoLoader {
    static let queue = DispatchQueue(label: "org.emexlabs.nyxian.bootloader.bootlogo", qos: .userInitiated)

    static func sharedScriptURL() -> URL? {
        Bundle.main.url(forResource: "bootlogo", withExtension: "js", subdirectory: "Shared")
            ?? Bundle.main.url(forResource: "bootlogo", withExtension: "js")
    }

    static func loadSharedScene(environment: BootLogoEnvironment) throws -> BootLogoScene {
        guard let url = sharedScriptURL() else {
            throw BootLogoError.scriptMissing("Shared/bootlogo.js")
        }
        let sharedRoot = url.deletingLastPathComponent().resolvingSymlinksInPath().standardizedFileURL
        return try BootLogoEngine.evaluate(scriptURL: url, environment: environment) { rel in
            let candidate = sharedRoot.appendingPathComponent(rel).resolvingSymlinksInPath().standardizedFileURL
            return candidate.path.hasPrefix(sharedRoot.path + "/") ? candidate : nil
        }
    }

    /// Verifies slot signature BEFORE reading manifest.plist or any slot JS/asset.
    static func loadVerifiedSlotScene(
        slot: URL,
        environment: BootLogoEnvironment
    ) -> BootLogoScene? {
        var trustError: NSError?
        guard NXROMDeviceVerifyRelease(slot.path, &trustError) else {
            bootLog("bootloader: boot logo skipped, slot not verified: \(trustError?.localizedDescription ?? "unknown")")
            return nil
        }
        let manifestURL = slot.appendingPathComponent("manifest.plist")
        guard let manifest = try? ROMManifest(manifestPlistURL: manifestURL),
              let entry = manifest.bootAnimationEntry,
              !entry.isEmpty,
              !entry.hasPrefix("/") else {
            return nil
        }
        guard let scriptURL = try? slotFile(entry, in: slot) else {
            bootLog("bootloader: boot logo entry escapes slot: \(entry)")
            return nil
        }
        do {
            return try BootLogoEngine.evaluate(scriptURL: scriptURL, environment: environment) { rel in
                try? slotFile(rel, in: slot)
            }
        } catch {
            bootLog("bootloader: slot boot logo failed (\(error.localizedDescription)); falling back to Shared")
            return nil
        }
    }
}

// MARK: - Host View

@MainActor
final class BootLogoView: UIView {
    private var sceneRoot: CALayer?
    private var generation: UInt64 = 0
    private var lastKey: String?
    
    override init(frame: CGRect) {
        super.init(frame: frame)
        backgroundColor = .clear
        isUserInteractionEnabled = false
    }
    
    required init?(coder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }
    
    func makeEnvironment(slot: String) -> BootLogoEnvironment {
        let scale = window?.windowScene?.screen.scale ?? UIScreen.main.scale
        return BootLogoEnvironment(
            width: bounds.width,
            height: bounds.height,
            scale: scale,
            dark: traitCollection.userInterfaceStyle != .light,
            reduceMotion: UIAccessibility.isReduceMotionEnabled,
            slot: slot
        )
    }
    
    /// Loads Shared/bootlogo.js asynchronously (trusted app bundle resource).
    func loadSharedLogoIfNeeded(slot: String = "Super", onFailure: @escaping () -> Void) {
        guard bounds.width > 0, bounds.height > 0 else { return }
        let env = makeEnvironment(slot: slot)
        let key = cacheKey(env, source: "shared")
        guard key != lastKey else { return }
        lastKey = key
        generation &+= 1
        let gen = generation
        
        BootLogoLoader.queue.async { [weak self] in
            do {
                let scene = try BootLogoLoader.loadSharedScene(environment: env)
                DispatchQueue.main.async {
                    guard let self, self.generation == gen else { return }
                    self.install(scene: scene)
                }
            } catch {
                bootLog("bootloader: shared boot logo failed: \(error.localizedDescription)")
                DispatchQueue.main.async {
                    guard let self, self.generation == gen else { return }
                    onFailure()
                }
            }
        }
    }
    
    /// Loads a verified A/B slot boot animation, falling back to Shared/bootlogo.js.
    func loadVerifiedSlotLogo(slotURL: URL, slotName: String, onFailure: @escaping () -> Void) {
        guard bounds.width > 0, bounds.height > 0 else { return }
        let env = makeEnvironment(slot: slotName)
        let key = cacheKey(env, source: "slot:\(slotName)")
        guard key != lastKey else { return }
        lastKey = key
        generation &+= 1
        let gen = generation
        
        BootLogoLoader.queue.async { [weak self] in
            let scene: BootLogoScene
            if let slotScene = BootLogoLoader.loadVerifiedSlotScene(slot: slotURL, environment: env) {
                scene = slotScene
            } else if let fallback = try? BootLogoLoader.loadSharedScene(environment: env) {
                scene = fallback
            } else {
                DispatchQueue.main.async {
                    guard let self, self.generation == gen else { return }
                    onFailure()
                }
                return
            }
            DispatchQueue.main.async {
                guard let self, self.generation == gen else { return }
                self.install(scene: scene)
            }
        }
    }
    
    func install(scene: BootLogoScene) {
        removeScene()
        let root = BootLogoEngine.makeLayerTree(from: scene, bounds: bounds)
        layer.addSublayer(root)
        sceneRoot = root
    }
    
    func stop() {
        generation &+= 1
        removeScene()
    }
    
    private func removeScene() {
        guard let root = sceneRoot else { return }
        removeAnimationsRecursively(root)
        root.removeFromSuperlayer()
        sceneRoot = nil
    }
    
    private func removeAnimationsRecursively(_ layer: CALayer) {
        layer.removeAllAnimations()
        layer.sublayers?.forEach(removeAnimationsRecursively)
        if let mask = layer.mask { removeAnimationsRecursively(mask) }
    }
    
    private func cacheKey(_ env: BootLogoEnvironment, source: String) -> String {
        "\(source)|\(Int(env.width))x\(Int(env.height))@\(env.scale)|\(env.dark ? "d" : "l")|\(env.reduceMotion ? "rm" : "m")"
    }
    
    /// Plays a dive-through exit directly on the scene's Core Animation layers.
    /// Returns `false` if no JS scene is active (caller should animate fallback `logoView`).
    @discardableResult
    func playExitTransition(duration: TimeInterval = 0.62, reduceMotion: Bool) -> Bool {
        generation &+= 1
        guard let root = sceneRoot else { return false }
        
        let d = max(0.32, duration)
        let now = root.convertTime(CACurrentMediaTime(), from: nil)
        
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        
        if reduceMotion {
            let startOpacity = root.presentation()?.opacity ?? root.opacity
            let fade = CABasicAnimation(keyPath: "opacity")
            fade.fromValue = startOpacity
            fade.toValue = Float(0.0)
            fade.beginTime = now
            fade.duration = d
            fade.timingFunction = CAMediaTimingFunction(name: .easeOut)
            fade.fillMode = .backwards
            root.opacity = 0.0
            root.add(fade, forKey: "bootlogo.exit.opacity")
            CATransaction.commit()
            return true
        }
        
        let startBg = (root.presentation()?.backgroundColor ?? root.backgroundColor)
        ?? UIColor.black.cgColor
        let bgFade = CABasicAnimation(keyPath: "backgroundColor")
        bgFade.fromValue = startBg
        bgFade.toValue = UIColor.clear.cgColor
        bgFade.beginTime = now + d * 0.22
        bgFade.duration = d * 0.56
        bgFade.timingFunction = CAMediaTimingFunction(name: .easeInEaseOut)
        bgFade.fillMode = .backwards
        root.backgroundColor = UIColor.clear.cgColor
        root.add(bgFade, forKey: "bootlogo.exit.bg")
        
        if let rig = findLayer(named: "planet-rig", in: root) {
            if let stars = findLayer(named: "stars", in: root) {
                animateExitScale(
                    stars,
                    factor: 1.48,
                    begin: now,
                    duration: d * 0.72,
                    timing: CAMediaTimingFunction(controlPoints: 0.45, 0.0, 0.85, 0.45)
                )
                animateExitFade(
                    stars,
                    begin: now,
                    duration: d * 0.56,
                    timing: CAMediaTimingFunction(name: .easeIn)
                )
            }
            
            if let meteors = findLayer(named: "shooting-stars", in: root) {
                animateExitFade(
                    meteors,
                    begin: now,
                    duration: d * 0.28,
                    timing: CAMediaTimingFunction(name: .easeOut)
                )
            }
            
            if let corona = findLayer(named: "planet-ambient-glow", in: root) {
                let startOpacity = corona.presentation()?.opacity ?? corona.opacity
                corona.removeAnimation(forKey: "corona-breath")
                animateExitScale(
                    corona,
                    factor: 2.1,
                    begin: now + d * 0.12,
                    duration: d * 0.76,
                    timing: CAMediaTimingFunction(name: .easeOut)
                )
                let bloom = CAKeyframeAnimation(keyPath: "opacity")
                bloom.values = [startOpacity, min(1.0, startOpacity + 0.38), Float(0.0)]
                bloom.keyTimes = [0.0, 0.30, 1.0]
                bloom.timingFunctions = [
                    CAMediaTimingFunction(name: .easeOut),
                    CAMediaTimingFunction(name: .easeIn),
                ]
                bloom.beginTime = now
                bloom.duration = d * 0.84
                bloom.fillMode = .backwards
                corona.opacity = 0.0
                corona.add(bloom, forKey: "bootlogo.exit.bloom")
            }
            
            if let ringFront = findLayer(named: "ring-front", in: root) {
                animateExitScale(
                    ringFront,
                    factor: 1.28,
                    begin: now + d * 0.12,
                    duration: d * 0.84,
                    timing: CAMediaTimingFunction(controlPoints: 0.50, 0.0, 0.90, 0.35)
                )
            }
            
            if let ringBack = findLayer(named: "ring-back", in: root) {
                animateExitScale(
                    ringBack,
                    factor: 0.88,
                    begin: now + d * 0.12,
                    duration: d * 0.84,
                    timing: CAMediaTimingFunction(controlPoints: 0.50, 0.0, 0.90, 0.35)
                )
            }
            
            animateDiveThrough(rig, targetScale: 3.1, begin: now, duration: d * 0.96)
            animateExitFade(
                rig,
                begin: now + d * 0.34,
                duration: d * 0.56,
                timing: CAMediaTimingFunction(name: .easeIn)
            )
        } else {
            // Generic fallback for custom A/B ROM scripts without standard layer IDs.
            animateDiveThrough(root, targetScale: 2.2, begin: now, duration: d * 0.92)
            animateExitFade(
                root,
                begin: now + d * 0.24,
                duration: d * 0.62,
                timing: CAMediaTimingFunction(name: .easeIn)
            )
        }
        
        CATransaction.commit()
        return true
    }
    
    private func animateDiveThrough(_ layer: CALayer, targetScale: CGFloat, begin: CFTimeInterval, duration: CFTimeInterval) {
        let startTransform = layer.presentation()?.transform ?? layer.transform
        let pullback = CATransform3DScale(startTransform, 0.94, 0.94, 1.0)
        let punchOut = CATransform3DScale(startTransform, targetScale, targetScale, 1.0)
        
        layer.removeAnimation(forKey: "reveal")
        layer.removeAnimation(forKey: "float")
        
        let zoom = CAKeyframeAnimation(keyPath: "transform")
        zoom.values = [
            NSValue(caTransform3D: startTransform),
            NSValue(caTransform3D: pullback),
            NSValue(caTransform3D: punchOut),
        ]
        zoom.keyTimes = [0.0, 0.18, 1.0]
        zoom.timingFunctions = [
            CAMediaTimingFunction(name: .easeOut),
            CAMediaTimingFunction(controlPoints: 0.55, 0.0, 0.90, 0.35),
        ]
        zoom.beginTime = begin
        zoom.duration = duration
        zoom.fillMode = .backwards
        
        layer.transform = punchOut
        layer.add(zoom, forKey: "bootlogo.exit.transform")
    }
    
    private func animateExitScale(
        _ layer: CALayer,
        factor: CGFloat,
        begin: CFTimeInterval,
        duration: CFTimeInterval,
        timing: CAMediaTimingFunction
    ) {
        let startTransform = layer.presentation()?.transform ?? layer.transform
        let endTransform = CATransform3DScale(startTransform, factor, factor, 1.0)
        let anim = CABasicAnimation(keyPath: "transform")
        anim.fromValue = NSValue(caTransform3D: startTransform)
        anim.toValue = NSValue(caTransform3D: endTransform)
        anim.beginTime = begin
        anim.duration = duration
        anim.timingFunction = timing
        anim.fillMode = .backwards
        layer.transform = endTransform
        layer.add(anim, forKey: "bootlogo.exit.scale")
    }
    
    private func animateExitFade(
        _ layer: CALayer,
        begin: CFTimeInterval,
        duration: CFTimeInterval,
        timing: CAMediaTimingFunction
    ) {
        let startOpacity = layer.presentation()?.opacity ?? layer.opacity
        let anim = CABasicAnimation(keyPath: "opacity")
        anim.fromValue = startOpacity
        anim.toValue = Float(0.0)
        anim.beginTime = begin
        anim.duration = duration
        anim.timingFunction = timing
        anim.fillMode = .backwards
        layer.opacity = 0.0
        layer.add(anim, forKey: "bootlogo.exit.opacity")
    }
    
    private func findLayer(named name: String, in root: CALayer) -> CALayer? {
        if root.name == name { return root }
        for sub in root.sublayers ?? [] {
            if let found = findLayer(named: name, in: sub) { return found }
        }
        return nil
    }
}
