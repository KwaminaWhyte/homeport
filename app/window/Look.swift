import SwiftUI

/// How Homeport looks. Warm and playful, never neon. The cream porthole from the icon is its one signature: games are
/// dropped into it, its ring fills while one is being made, and it opens onto the game. The window is dark glass lit by the
/// game's own color. Cream is for what can be pressed or read, coral only for "now".
enum Look {
    static let ink = Color(red: 0.075, green: 0.043, blue: 0.067)
    static let cream = Color(red: 0.992, green: 0.961, blue: 0.890)
    static let quiet = cream.opacity(0.74)
    static let coral = Color(red: 1.0, green: 0.36, blue: 0.36)
    static let violet = Color(red: 0.43, green: 0.10, blue: 0.80)
    static let edge = Color.white.opacity(0.13)

    static func title(_ size: CGFloat) -> Font { .system(size: size, weight: .heavy, design: .rounded) }
    static func label(_ size: CGFloat = 13) -> Font { .system(size: size, weight: .semibold, design: .rounded) }
}

/// Springs, so that a movement can be turned around half way. None of them when the Mac is set to reduce motion.
@MainActor enum Motion {
    static var still: Bool { NSWorkspace.shared.accessibilityDisplayShouldReduceMotion }
    static var follow: Animation? { still ? nil : .interactiveSpring(response: 0.22, dampingFraction: 0.78) }
    static var quick: Animation? { still ? nil : .spring(duration: 0.28, bounce: 0.15) }
    static var settle: Animation? { still ? nil : .spring(duration: 0.48, bounce: 0.16) }
    static var open: Animation? { still ? nil : .spring(duration: 0.9, bounce: 0.14) }
}

extension AnyTransition {
    /// From one page to another. The new one comes softly and the old one is gone at once: two whole pages that move together are too much to
    /// lay out for each picture, and the window stutters. What should move is one picture: see Arriving.
    static var page: AnyTransition { .asymmetric(insertion: .opacity, removal: .identity) }
}

extension View {
    /// The same for a page that stays when the player leaves it. Nobody can press, hear or reach it then.
    func shown(_ on: Bool) -> some View {
        opacity(on ? 1 : 0).animation(on ? Motion.settle : nil, value: on).transaction { if !on { $0.animation = nil } }.allowsHitTesting(on).disabled(!on).accessibilityHidden(!on)
    }
}

/// Grows out of the side where the player clicked, once, when its page opens.
struct Arriving: ViewModifier {
    let from: UnitPoint?
    @State private var there = false
    func body(content: Content) -> some View {
        content.scaleEffect(there || from == nil || Motion.still ? 1 : 0.8, anchor: from ?? .center)
            .onAppear { withAnimation(Motion.settle) { there = true } }
    }
}

/// Small knocks on trackpads that have them.
@MainActor enum Touch {
    static func snap() { NSHapticFeedbackManager.defaultPerformer.perform(.alignment, performanceTime: .drawCompleted) }
    static func done() { NSHapticFeedbackManager.defaultPerformer.perform(.levelChange, performanceTime: .drawCompleted) }
}

extension Color {
    /// "8E1B1B"
    init(hex: String) {
        let value = UInt32(hex, radix: 16) ?? 0x4A1D33
        self.init(red: Double(value >> 16 & 255) / 255, green: Double(value >> 8 & 255) / 255, blue: Double(value & 255) / 255)
    }
}

extension Game {
    var color: Color { Color(hex: tint ?? "") }
}

/// The one thing to do next: cream, with dark text.
struct MainButton: ButtonStyle {
    @Environment(\.isEnabled) private var enabled
    @State private var near = false
    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(Look.label(15)).foregroundStyle(Look.ink)
            .padding(.horizontal, 24).frame(height: 44)
            .background(Look.cream, in: Capsule())
            .shadow(color: Look.cream.opacity(near && enabled ? 0.35 : 0), radius: 18)
            .opacity(enabled ? 1 : 0.45)
            .scaleEffect(Motion.still ? 1 : configuration.isPressed ? 0.95 : near && enabled ? 1.03 : 1)
            .brightness(configuration.isPressed ? -0.1 : 0)
            .contentShape(Capsule())
            .onHover { near = $0 }
            .animation(Motion.quick, value: configuration.isPressed).animation(Motion.quick, value: near)
    }
}

/// Everything else that can be pressed: clear glass, which the system bends and lights under the pointer.
struct GlassButton: ButtonStyle {
    var height: CGFloat = 44, round = false
    @Environment(\.isEnabled) private var enabled
    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(Look.label(round ? 15 : 13)).foregroundStyle(Look.cream)
            .padding(.horizontal, round ? 0 : 18).frame(width: round ? height : nil, height: height)
            .contentShape(Capsule())
            .glass(in: .capsule, interactive: enabled)
            .opacity(enabled ? 1 : 0.45)
            .scaleEffect(configuration.isPressed && !Motion.still ? 0.95 : 1)
            .animation(Motion.quick, value: configuration.isPressed)
    }
}

/// "Left click, arrows" as two keys.
struct Keys: View {
    let text: String

    var body: some View {
        HStack(spacing: 5) {
            ForEach(text.components(separatedBy: ", "), id: \.self) { key in
                Text(key.prefix(1).uppercased() + key.dropFirst())
                    .font(Look.label(12)).foregroundStyle(Look.cream)
                    .padding(.horizontal, 8).frame(minWidth: 26, minHeight: 24)
                    .background(Color.white.opacity(0.11), in: RoundedRectangle(cornerRadius: 6, style: .continuous))
                    .overlay(RoundedRectangle(cornerRadius: 6, style: .continuous).strokeBorder(Look.edge))
            }
        }
    }
}

/// One shake of the head, each time `count` grows.
struct Shake: GeometryEffect {
    var count: CGFloat
    var animatableData: CGFloat { get { count } set { count = newValue } }
    func effectValue(size: CGSize) -> ProjectionTransform { ProjectionTransform(CGAffineTransform(translationX: 7 * sin(count * .pi * 6) * (1 - count.truncatingRemainder(dividingBy: 1)), y: 0)) }
}
