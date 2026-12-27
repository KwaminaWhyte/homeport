// app_icon <icon.png> <out.icns>: Homeport's own icon, the square picture cut to the shape and margin Mac icons have.
import AppKit
import SwiftUI
import UniformTypeIdentifiers

guard let source = CGImageSourceCreateWithURL(URL(fileURLWithPath: CommandLine.arguments[1]) as CFURL, nil),
      let picture = CGImageSourceCreateImageAtIndex(source, 0, nil),
      let out = CGImageDestinationCreateWithURL(URL(fileURLWithPath: CommandLine.arguments[2]) as CFURL, UTType.icns.identifier as CFString, 7, nil)
else { exit(1) }
for size in [16, 32, 64, 128, 256, 512, 1024] {
    guard let g = CGContext(data: nil, width: size, height: size, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else { exit(1) }
    let all = CGFloat(size), tile = CGRect(x: 0, y: 0, width: all, height: all).insetBy(dx: all * 100 / 1024, dy: all * 100 / 1024)
    g.interpolationQuality = .high
    g.addPath(RoundedRectangle(cornerRadius: tile.width * 0.225, style: .continuous).path(in: tile).cgPath)
    g.clip()
    // A little closer than the original, so that the face still reads at 16 points.
    g.draw(picture, in: tile.insetBy(dx: -tile.width * 0.08, dy: -tile.width * 0.08).offsetBy(dx: 0, dy: -tile.width * 0.01))
    guard let made = g.makeImage() else { exit(1) }
    // 64 and 1024 exist only as the double sizes of 32 and 512, and are left out unless they say so.
    let dots = size == 64 || size == 1024 ? 144 : 72
    CGImageDestinationAddImage(out, made, [kCGImagePropertyDPIWidth: dots, kCGImagePropertyDPIHeight: dots] as CFDictionary)
}
exit(CGImageDestinationFinalize(out) ? 0 : 1)
