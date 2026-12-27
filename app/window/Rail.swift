import SwiftUI

/// The places to go, on glass along the left side.
struct Rail: View {
    @ObservedObject var chosen: Chosen
    @ObservedObject var works: Works
    @ObservedObject var maker: Maker
    @ObservedObject var diary: Diary
    @Environment(\.openSettings) private var openSettings
    @Namespace private var space

    static let width: CGFloat = 92

    var body: some View {
        VStack(spacing: 6) {
            ForEach([Page.library, .check, .activity]) { page in
                let here = chosen.page == page || (page == .library && chosen.page == .game)
                Button { chosen.go(page) } label: {
                    item(page.symbol, page == .check ? "Check" : page.name, here)
                        .overlay(alignment: .topTrailing) { if page == .activity { busy } }
                        .background { if here { RoundedRectangle(cornerRadius: 16, style: .continuous).fill(.white.opacity(0.15)).matchedGeometryEffect(id: "here", in: space) } }
                }
                .buttonStyle(Lift()).help(page.name).accessibilityLabel(page.name).accessibilityAddTraits(here ? .isSelected : [])
            }
            Spacer()
            Button { openSettings() } label: { item("gearshape.fill", "Settings", false) }.buttonStyle(Lift()).help("Settings").accessibilityLabel("Settings")
        }
        .padding(7)
        .glassEffect(.regular, in: .rect(cornerRadius: 23))
        .padding(.leading, 12).padding(.top, 44).padding(.bottom, 14) // under the window's own buttons
        .frame(width: Self.width)
        .animation(Motion.settle, value: chosen.page)
    }

    private func item(_ symbol: String, _ name: String, _ here: Bool) -> some View {
        VStack(spacing: 5) {
            Image(systemName: symbol).font(.system(size: 18, weight: .semibold)).frame(height: 22)
            Text(name).font(Look.label(11)).lineLimit(1)
        }
        .foregroundStyle(here ? Look.cream : Look.quiet)
        .frame(maxWidth: .infinity).frame(height: 58).contentShape(Rectangle())
    }

    /// The game being made, wherever the player is.
    @ViewBuilder private var busy: some View {
        if works.current != nil {
            ZStack {
                Circle().stroke(Look.cream.opacity(0.25), lineWidth: 3)
                Circle().trim(from: 0, to: max(maker.done, 0.06)).stroke(Look.coral, style: StrokeStyle(lineWidth: 3, lineCap: .round)).rotationEffect(.degrees(-90))
                    .animation(Motion.settle, value: maker.done)
            }
            .frame(width: 14).padding(7).transition(.opacity)
        }
    }
}

/// The top of a page: its name, and what goes with it.
struct Heading<Extra: View>: View {
    let title: String, words: String
    @ViewBuilder let extra: Extra

    var body: some View {
        HStack(alignment: .center, spacing: 12) {
            VStack(alignment: .leading, spacing: 2) {
                Text(title).font(Look.title(34)).accessibilityAddTraits(.isHeader)
                if !words.isEmpty { Text(words).font(.system(size: 14)).foregroundStyle(Look.quiet) }
            }
            Spacer(minLength: 12)
            extra
        }
        .padding(.horizontal, 28).padding(.top, 34).padding(.bottom, 16)
    }
}

/// Things that belong together, on darker glass. Not real glass: that is for what floats over a page.
struct Panel: ViewModifier {
    var radius: CGFloat = 20
    func body(content: Content) -> some View {
        content.background(Look.ink.opacity(0.42), in: RoundedRectangle(cornerRadius: radius, style: .continuous))
            .overlay(RoundedRectangle(cornerRadius: radius, style: .continuous).strokeBorder(Look.edge))
    }
}
extension View {
    func panel(_ radius: CGFloat = 20) -> some View { modifier(Panel(radius: radius)) }
    /// What scrolls up goes under the heading softly.
    func fading() -> some View { mask { VStack(spacing: 0) { LinearGradient(colors: [.clear, .black], startPoint: .top, endPoint: .bottom).frame(height: 14); Color.black } } }
}

/// Pressed things give way a little.
struct Lift: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        configuration.label.scaleEffect(configuration.isPressed && !Motion.still ? 0.94 : 1).animation(Motion.quick, value: configuration.isPressed)
    }
}

/// A few choices, one of them made.
struct Choice<Value: Hashable>: View {
    let values: [(Value, String)]
    @Binding var value: Value
    @Namespace private var space

    var body: some View {
        HStack(spacing: 2) {
            ForEach(values, id: \.0) { one, name in
                Button { withAnimation(Motion.settle) { value = one } } label: {
                    Text(name).font(Look.label(13)).foregroundStyle(value == one ? Look.ink : Look.cream)
                        .padding(.horizontal, 14).frame(height: 30).contentShape(Capsule())
                        .background { if value == one { Capsule().fill(Look.cream).matchedGeometryEffect(id: "value", in: space) } }
                }
                .buttonStyle(Lift()).accessibilityAddTraits(value == one ? .isSelected : [])
            }
        }
        .padding(4).background(Look.ink.opacity(0.42), in: Capsule()).overlay(Capsule().strokeBorder(Look.edge))
        .fixedSize()
    }
}
