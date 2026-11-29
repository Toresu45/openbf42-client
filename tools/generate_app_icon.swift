// SPDX-License-Identifier: GPL-3.0-or-later
// Build with swift tools/generate_app_icon.swift resources/OpenBF42.icns.
import CoreGraphics
import Foundation
import ImageIO
import UniformTypeIdentifiers

let rgb = CGColorSpace(name: CGColorSpace.sRGB)!

func color(_ hex: UInt32, _ alpha: CGFloat = 1) -> CGColor {
    let channels = [16, 8, 0].map { CGFloat((hex >> $0) & 255) / 255 }
    return CGColor(colorSpace: rgb, components: channels + [alpha])!
}

func plate(_ inset: CGFloat, top: CGFloat, height: CGFloat, radius: CGFloat) -> CGPath {
    let rect = CGRect(x: inset, y: top, width: 1024 - 2 * inset, height: height)
    return CGPath(roundedRect: rect, cornerWidth: radius, cornerHeight: radius, transform: nil)
}

func outline(_ points: [(Int,Int)], into path: CGMutablePath) {
    for (index,p) in points.enumerated() {
        let point = CGPoint(x: p.0, y: p.1)
        if index == 0 { path.move(to: point) } else { path.addLine(to: point) }
    }
    path.closeSubpath()
}

func drawIcon(size: Int) -> CGImage {
    let ctx = CGContext(data: nil, width: size, height: size, bitsPerComponent: 8,
                        bytesPerRow: size * 4, space: rgb,
                        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.translateBy(x: 0, y: CGFloat(size))
    ctx.scaleBy(x: CGFloat(size) / 1024, y: -CGFloat(size) / 1024)

    func fill(_ path: CGPath, _ ink: CGColor) {
        ctx.addPath(path)
        ctx.setFillColor(ink)
        ctx.drawPath(using: .eoFill)
    }
    func gradient(_ path: CGPath, _ colors: [CGColor], _ start: CGPoint, _ end: CGPoint) {
        ctx.saveGState()
        ctx.addPath(path)
        ctx.clip(using: .evenOdd)
        let gradient = CGGradient(colorsSpace: rgb, colors: colors as CFArray, locations: nil)!
        ctx.drawLinearGradient(gradient, start: start, end: end, options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
        ctx.restoreGState()
    }
    func bevel(_ path: CGPath, _ width: CGFloat, _ ink: CGColor) {
        ctx.addPath(path)
        ctx.setLineWidth(width)
        ctx.setStrokeColor(ink)
        ctx.strokePath()
    }

    fill(plate(55, top: 62, height: 910, radius: 203), color(0x213029, 0.24))
    gradient(plate(54, top: 49, height: 912, radius: 205),
             [color(0x647158), color(0x434e3b), color(0x29352d)], CGPoint(x: 54, y: 49), CGPoint(x: 460, y: 960))
    let enamel = plate(64, top: 59, height: 892, radius: 198)
    gradient(enamel, [color(0x63704b), color(0x505e40), color(0x3f4c35)],
             CGPoint(x: 64, y: 59), CGPoint(x: 470, y: 951))
    bevel(enamel, 5, color(0x748060))
    bevel(plate(91, top: 86, height: 838, radius: 175), 4, color(0x384831))
    bevel(plate(92, top: 90, height: 831, radius: 172), 2, color(0x93a276, 0.28))

    let digits = CGMutablePath()
    outline([(352,311),(451,311),(451,544),(491,544),(491,617),(451,617),(451,707),
             (371,707),(371,617),(178,617),(178,551)], into: digits)
    outline([(371,416),(276,544),(371,544)], into: digits)
    outline([(525,374),(589,311),(765,311),(830,375),(830,484),(617,630),(835,630),(835,707),
             (521,707),(521,604),(744,452),(744,405),(728,389),(626,389),(607,408),(607,443),(525,443)], into: digits)
    ctx.translateBy(x: 5, y: 11)
    fill(digits, color(0x253124, 0.7))
    ctx.translateBy(x: 0, y: -7)
    gradient(digits, [color(0xf3eed6), color(0xded7b8)], CGPoint(x: 0, y: 311), CGPoint(x: 0, y: 707))
    return ctx.makeImage()!
}

func generate(to output: URL) throws {
    // Each PNG has its own big-endian ICNS element header. Retina entries
    // retain their logical size even when a 1x entry has the same pixel count.
    func element(_ type: String, _ content: Data) -> Data {
        var length = UInt32(content.count + 8).bigEndian
        var entry = Data(type.utf8)
        withUnsafeBytes(of: &length) { entry.append(contentsOf: $0) }
        entry.append(content)
        return entry
    }

    var rendered = [Int: Data]()
    var entries = Data()
    for (type, pixels) in [("icp4",16),("icp5",32),("icp6",64),("ic07",128),
                           ("ic08",256),("ic09",512),("ic10",1024),("ic11",32),
                           ("ic12",64),("ic13",256),("ic14",512)] {
        if rendered[pixels] == nil {
            let png = NSMutableData()
            guard let writer = CGImageDestinationCreateWithData(png, UTType.png.identifier as CFString, 1, nil)
            else { throw CocoaError(.fileWriteUnknown) }
            CGImageDestinationAddImage(writer, drawIcon(size: pixels), nil)
            guard CGImageDestinationFinalize(writer) else { throw CocoaError(.fileWriteUnknown) }
            rendered[pixels] = png as Data
        }
        entries.append(element(type, rendered[pixels]!))
    }
    try element("icns", entries).write(to: output, options: .atomic)
}

guard CommandLine.arguments.count == 2 else {
    FileHandle.standardError.write(Data("Usage: swift tools/generate_app_icon.swift <output.icns>\n".utf8))
    exit(2)
}
try generate(to: URL(fileURLWithPath: CommandLine.arguments[1]))
