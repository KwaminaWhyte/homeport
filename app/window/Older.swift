import SwiftUI

/// What the window uses of macOS 15 and 26, and what stands in for it on macOS 14. The version is asked for here and in
/// Swipes.swift only, so that the rest of the window reads the same for all of them.
@MainActor enum Older {
    /// Draws the window as it is on macOS 14. Only tests/pictures.sh sets it, to look at that on a newer Mac.
    static var pretended = false
}

extension View {
    /// Glass, for what floats over a page. Before macOS 26 a plain material with a thin edge. What can be pressed is `interactive`.
    @ViewBuilder func glass(in shape: some InsettableShape, interactive: Bool = false) -> some View {
        if #available(macOS 26, *), !Older.pretended {
            glassEffect(.regular.interactive(interactive), in: shape)
        } else {
            modifier(PlainGlass(shape: shape, interactive: interactive))
        }
    }

    /// Behind a window that is not the main one, such as the settings.
    @ViewBuilder func behindWindow(_ back: some View) -> some View {
        if #available(macOS 15, *), !Older.pretended {
            containerBackground(for: .window) { back }
        } else {
            background { back.ignoresSafeArea() }
        }
    }
}

/// Pieces of glass that are near each other and are drawn as one. A plain material needs nothing around it.
struct GlassGroup<Content: View>: View {
    var spacing: CGFloat
    @ViewBuilder let content: Content

    var body: some View {
        if #available(macOS 26, *), !Older.pretended {
            GlassEffectContainer(spacing: spacing) { content }
        } else {
            content
        }
    }
}

/// The material that stands in for glass. Glass lights its own edge and sets itself apart from what is under it. A material does
/// neither, so it gets a little light and an edge. Nothing shows through when the Mac is set to that, as in Backdrop.swift.
private struct PlainGlass<Outline: InsettableShape>: ViewModifier {
    let shape: Outline, interactive: Bool
    @State private var near = false
    @Environment(\.accessibilityReduceTransparency) private var solid
    @Environment(\.colorSchemeContrast) private var contrast

    func body(content: Content) -> some View {
        let strong = contrast == .increased, clear = !solid && !strong
        content
            .background {
                ZStack {
                    if clear { shape.fill(.thinMaterial) }
                    shape.fill(Look.ink.opacity(clear ? 0.6 : 1)) // the words stay readable over a bright picture
                    shape.fill(Look.cream.opacity(near && interactive ? 0.24 : 0.13))
                }
                .animation(Motion.quick, value: near)
            }
            .overlay(shape.strokeBorder(Look.cream.opacity(strong ? 0.8 : 0.22)).allowsHitTesting(false))
            .onHover { near = $0 }
    }
}

extension Color {
    /// This color with a part of another in it. Before macOS 15 it is worked out here, in Oklab as the system does.
    @MainActor func blended(with other: Color, by part: Double) -> Color {
        if #available(macOS 15, *), !Older.pretended { return mix(with: other, by: part) }
        let part = Float(min(max(part, 0), 1)), plain = EnvironmentValues()
        let a = resolve(in: plain), b = other.resolve(in: plain)
        let lab = Self.lab(a) * (1 - part) + Self.lab(b) * part
        let cones = SIMD3(lab.x + 0.3963377774 * lab.y + 0.2158037573 * lab.z,
                          lab.x - 0.1055613458 * lab.y - 0.0638541728 * lab.z,
                          lab.x - 0.0894841775 * lab.y - 1.2914855480 * lab.z)
        let c = cones * cones * cones
        return Color(Resolved(colorSpace: .sRGBLinear,
                              red: 4.0767416621 * c.x - 3.3077115913 * c.y + 0.2309699292 * c.z,
                              green: -1.2684380046 * c.x + 2.6097574011 * c.y - 0.3413193965 * c.z,
                              blue: -0.0041960863 * c.x - 0.7034186147 * c.y + 1.7076147010 * c.z,
                              opacity: a.opacity * (1 - part) + b.opacity * part))
    }

    private static func lab(_ color: Resolved) -> SIMD3<Float> {
        let r = color.linearRed, g = color.linearGreen, b = color.linearBlue
        let l = cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b)
        let m = cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b)
        let s = cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b)
        return SIMD3(0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
                     1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
                     0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s)
    }
}
