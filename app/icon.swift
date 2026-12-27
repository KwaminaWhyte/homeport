// icon <game.ico> <out.icns>: the game's small Windows icon, its pixels kept sharp, on a tile like other Mac icons.
import AppKit
import ImageIO
import UniformTypeIdentifiers

let from = URL(fileURLWithPath: CommandLine.arguments[1]), to = URL(fileURLWithPath: CommandLine.arguments[2])
guard let source = CGImageSourceCreateWithURL(from as CFURL, nil), let small = CGImageSourceCreateImageAtIndex(source, 0, nil),
      let out = CGImageDestinationCreateWithURL(to as CFURL, UTType.icns.identifier as CFString, 7, nil) else { exit(1) }
for size in [16, 32, 64, 128, 256, 512, 1024] {
    guard let g = CGContext(data: nil, width: size, height: size, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else { exit(1) }
    let all = CGFloat(size), tile = CGRect(x: 0, y: 0, width: all, height: all).insetBy(dx: all * 0.1, dy: all * 0.1)
    g.addPath(CGPath(roundedRect: tile, cornerWidth: tile.width * 0.225, cornerHeight: tile.width * 0.225, transform: nil))
    g.setFillColor(CGColor(srgbRed: 0.96, green: 0.95, blue: 0.92, alpha: 1))
    g.fillPath()
    // Whole multiples of the original pixels, where there is room for them.
    let room = tile.width * 0.72, times = max(floor(room / CGFloat(small.width)), room / CGFloat(small.width) < 1 ? 0 : 1)
    let side = times > 0 ? CGFloat(small.width) * times : room
    g.interpolationQuality = times > 0 ? .none : .high
    let edge = ((all - side) / 2).rounded(.down)
    g.draw(small, in: CGRect(x: edge, y: edge, width: side, height: side))
    guard let picture = g.makeImage() else { exit(1) }
    CGImageDestinationAddImage(out, picture, nil)
}
exit(CGImageDestinationFinalize(out) ? 0 : 1)
