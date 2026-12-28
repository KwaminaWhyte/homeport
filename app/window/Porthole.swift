import SwiftUI

/// Where the pointer is in the window, or the file held over it. Only what watches it is drawn again when it moves.
@MainActor @Observable final class Pointer { var place: CGPoint? }

/// The ring from the icon with the cat behind its glass. `done` fills the ring; below 0.02 it only turns.
struct Porthole: View {
    var size: CGFloat
    var done: Double?
    var mood = Cat.Mood.calm
    var alive = true

    var body: some View {
        let ring = size * 0.075
        ZStack {
            Cat(mood: mood, alive: alive).padding(ring * 0.9)
            Circle().strokeBorder(done == nil ? Look.cream : Color(red: 0.25, green: 0.21, blue: 0.24), lineWidth: ring)
            if let done {
                if done < 0.02 && !Motion.still {
                    TimelineView(.animation) { now in
                        arc(ring, 0.18).rotationEffect(.degrees(now.date.timeIntervalSinceReferenceDate.truncatingRemainder(dividingBy: 1.4) / 1.4 * 360))
                    }
                } else { arc(ring, max(done, 0.02)).animation(Motion.settle, value: done) }
            }
        }
        .frame(width: size, height: size)
        .shadow(color: mood == .eager ? Look.coral.opacity(0.75) : .black.opacity(0.42), radius: size * (mood == .eager ? 0.16 : 0.1), y: mood == .eager ? 0 : size * 0.05)
        .accessibilityHidden(true)
    }

    private func arc(_ ring: CGFloat, _ part: Double) -> some View {
        Circle().inset(by: ring / 2).trim(from: 0, to: part)
            .stroke(Look.cream, style: StrokeStyle(lineWidth: ring, lineCap: .round)).rotationEffect(.degrees(-90))
    }
}

/// The cat from the icon, drawn so that it can look, blink and be glad. Its places are parts of the glass's radius, measured in icon.png.
struct Cat: View {
    enum Mood: CaseIterable { case calm, eager, busy, glad, sad, puzzled, asleep }
    var mood = Mood.calm, alive = true
    @Environment(Pointer.self) private var pointer: Pointer?
    @State private var shut = false

    var body: some View {
        GeometryReader { room in
            let r = room.size.width / 2, eyes = gaze(room.frame(in: .global))
            let up = mood == .eager ? -0.10 : mood == .busy ? 0.05 : mood == .sad ? 0.09 : mood == .asleep ? 0.12 : 0
            ZStack {
                LinearGradient(colors: [Color(red: 1, green: 0.27, blue: 0.27), Color(red: 0.72, green: 0.12, blue: 0.56), Look.violet, Color(red: 0.25, green: 0, blue: 0.62)],
                               startPoint: .bottomLeading, endPoint: .topTrailing)
                Ellipse().fill(LinearGradient(colors: [.white.opacity(0.42), .clear], startPoint: .top, endPoint: .center))
                    .frame(width: r * 1.5, height: r * 1.3).offset(x: -r * 0.12, y: -r * 0.32).blur(radius: r * 0.02)
                ZStack {
                    Head().fill(LinearGradient(colors: [Color(white: 0.08), .black], startPoint: .top, endPoint: .center))
                    Head().stroke(LinearGradient(colors: [Color(red: 0.75, green: 0.62, blue: 0.78), .clear], startPoint: .init(x: 0.5, y: 0.3), endPoint: .init(x: 0.5, y: 0.56)), lineWidth: r * 0.022)
                }
                .offset(x: eyes.width * r * 0.045, y: (up + eyes.height * 0.03) * r)
                ForEach([-1.0, 1.0], id: \.self) { side in
                    eye(r, side).offset(x: (side * 0.35 + eyes.width * 0.12) * r, y: (0.36 + up + eyes.height * 0.10) * r)
                    Circle().fill(Color(white: 0.03)).overlay(Circle().stroke(LinearGradient(colors: [Color(white: 0.45), .clear], startPoint: .top, endPoint: .center), lineWidth: r * 0.018))
                        .frame(width: r * 0.42).offset(x: side * 0.65 * r, y: (mood == .eager ? 0.68 : 0.79) * r)
                }
            }
            .frame(width: room.size.width, height: room.size.height)
            .rotationEffect(.degrees(mood == .puzzled ? 9 : 0)).scaleEffect(mood == .puzzled ? 1.12 : 1) // the glass stays filled when the head tilts
            .animation(Motion.follow, value: eyes).animation(Motion.settle, value: mood)
        }
        .clipShape(Circle())
        .task(id: alive) {
            while alive && !Motion.still && !Task.isCancelled {
                try? await Task.sleep(for: .seconds(.random(in: 2.6...6.5)))
                withAnimation(.easeIn(duration: 0.07)) { shut = true }
                try? await Task.sleep(for: .milliseconds(110))
                withAnimation(.easeOut(duration: 0.13)) { shut = false }
            }
        }
    }

    private var closed: Bool { mood == .glad || mood == .asleep }

    @ViewBuilder private func eye(_ r: CGFloat, _ side: Double) -> some View {
        let wide = mood == .eager ? 1.14 : mood == .puzzled ? (side < 0 ? 1.12 : 0.8) : 1.0
        ZStack {
            Ellipse().fill(Look.cream).frame(width: 0.37 * r * wide, height: 0.49 * r * wide)
                .mask { Lid(droop: mood == .sad ? 0.55 : 0, side: side).frame(width: 0.42 * r * wide, height: 0.5 * r * wide) }
                .scaleEffect(y: shut ? 0.06 : mood == .busy ? 0.72 : 1).opacity(closed ? 0 : 1)
            Smile().stroke(Look.cream, style: StrokeStyle(lineWidth: r * 0.09, lineCap: .round)).frame(width: 0.34 * r, height: 0.18 * r)
                .scaleEffect(y: mood == .asleep ? -0.7 : 1).opacity(closed ? 1 : 0)
        }
    }

    /// Which way it looks, each side from -1 to 1.
    private func gaze(_ frame: CGRect) -> CGSize {
        guard alive, !Motion.still, !closed, let to = pointer?.place else { return .zero }
        let x = to.x - frame.midX, y = to.y - frame.midY, far = max(hypot(x, y), 1), much = min(far / 260, 1)
        return CGSize(width: x / far * much, height: y / far * much)
    }

    private struct Head: Shape {
        func path(in box: CGRect) -> Path {
            let r = box.width / 2
            func at(_ x: Double, _ y: Double) -> CGPoint { CGPoint(x: box.midX + x * r, y: box.midY + y * r) }
            var path = Path()
            path.move(to: at(-1.1, 1.3))
            path.addQuadCurve(to: at(-0.79, 0.2), control: at(-0.98, 0.32))
            path.addQuadCurve(to: at(-0.70, -0.32), control: at(-0.78, -0.12))
            path.addQuadCurve(to: at(-0.62, -0.35), control: at(-0.68, -0.38))
            path.addQuadCurve(to: at(-0.255, -0.085), control: at(-0.42, -0.27))
            path.addQuadCurve(to: at(0.265, -0.085), control: at(0, -0.17))
            path.addQuadCurve(to: at(0.63, -0.35), control: at(0.43, -0.27))
            path.addQuadCurve(to: at(0.71, -0.32), control: at(0.69, -0.38))
            path.addQuadCurve(to: at(0.80, 0.2), control: at(0.79, -0.12))
            path.addQuadCurve(to: at(1.1, 1.3), control: at(0.99, 0.32))
            path.closeSubpath()
            return path
        }
    }
    /// What an upper lid leaves of an eye. It droops towards the outer corner.
    private struct Lid: Shape {
        var droop: Double, side: Double
        var animatableData: Double { get { droop } set { droop = newValue } }
        func path(in box: CGRect) -> Path {
            let outer = box.minY + box.height * droop, inner = box.minY + box.height * droop * 0.12
            var path = Path()
            path.move(to: CGPoint(x: box.minX, y: side < 0 ? outer : inner))
            path.addLine(to: CGPoint(x: box.maxX, y: side < 0 ? inner : outer))
            path.addLine(to: CGPoint(x: box.maxX, y: box.maxY))
            path.addLine(to: CGPoint(x: box.minX, y: box.maxY))
            path.closeSubpath()
            return path
        }
    }
    private struct Smile: Shape {
        func path(in box: CGRect) -> Path {
            var path = Path()
            path.move(to: CGPoint(x: box.minX, y: box.maxY))
            path.addQuadCurve(to: CGPoint(x: box.maxX, y: box.maxY), control: CGPoint(x: box.midX, y: box.minY - box.height * 0.8))
            return path
        }
    }
}
