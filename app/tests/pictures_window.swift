import SwiftUI

/// More of pictures.swift: the whole window, what floats over a page, and how the pages move. With LOOK=older these are the
/// stand-ins for macOS 14, which nobody here has.
extension Pictures {
    @MainActor static func window(_ chosen: Chosen, _ out: URL) {
        colors()
        for (name, contrast) in [("floating", ColorSchemeContrast.standard), ("floating-contrast", .increased)] {
            save(Floating().environment(\._colorSchemeContrast, contrast), CGSize(width: 640, height: 400), out.appendingPathComponent("\(name).png"))
        }
        chosen.welcoming = false
        for light in [false, true] {
            for page in [Page.library, .game] {
                chosen.go(page)
                save(MainView(library: chosen.library, maker: chosen.maker, chosen: chosen), CGSize(width: 1180, height: 780), out.appendingPathComponent("window-\(page)-\(light ? "light" : "dark").png"), light)
            }
        }
        swipes(chosen)
    }

    /// What floats must be readable over any picture, and set apart from it.
    private struct Floating: View {
        var body: some View {
            VStack(spacing: 0) {
                ForEach([Color.white, Color(hex: "4AC860"), Color(hex: "8E1B1B"), .black], id: \.self) { ground in
                    HStack(spacing: 14) {
                        Button("Convert again") {}.buttonStyle(GlassButton())
                        Button("Off") {}.buttonStyle(GlassButton()).disabled(true)
                        Button {} label: { Image(systemName: "ellipsis") }.buttonStyle(GlassButton(round: true))
                        Image(systemName: "play.fill").font(.system(size: 26)).offset(x: 2).frame(width: 76, height: 76).glass(in: .circle)
                        Text("Ready to play").font(Look.label()).foregroundStyle(Look.quiet).padding(20).glass(in: .rect(cornerRadius: 24))
                    }
                    .frame(maxWidth: .infinity, maxHeight: .infinity).background(ground)
                }
            }
            .foregroundStyle(Look.cream)
        }
    }

    /// The mix that is worked out for macOS 14 must be the system's own.
    @MainActor private static func colors() {
        guard #available(macOS 15, *) else { return }
        let was = Older.pretended, plain = EnvironmentValues()
        for (one, other) in [("8E1B1B", "336699"), ("000000", "FFFFFF"), ("00FF00", "FF00FF"), ("4A1D33", "FDF5E3")] {
            for part in [0, 0.25, 0.5, 0.9, 1] {
                Older.pretended = false
                let a = Color(hex: one).blended(with: Color(hex: other), by: part).resolve(in: plain)
                Older.pretended = true
                let b = Color(hex: one).blended(with: Color(hex: other), by: part).resolve(in: plain)
                check(max(abs(a.red - b.red), abs(a.green - b.green), abs(a.blue - b.blue)) < 0.002, "\(part) of \(other) in \(one)")
            }
        }
        Older.pretended = was
        print("ok      colors are mixed as the system does")
    }

    /// The pages follow the chosen game. On macOS 14 the chosen game must also follow the player's fingers, which AppKit tells of.
    @MainActor private static func swipes(_ chosen: Chosen) {
        chosen.go(.game)
        let window = NSWindow(contentRect: CGRect(x: 0, y: 0, width: 1180, height: 780), styleMask: [.borderless], backing: .buffered, defer: false)
        let host = NSHostingView(rootView: MainView(library: chosen.library, maker: chosen.maker, chosen: chosen).frame(width: 1180, height: 780))
        window.contentView = host
        host.layoutSubtreeIfNeeded()
        let rest = { (seconds: Double) in RunLoop.main.run(until: Date().addingTimeInterval(seconds)) }
        rest(1)
        func all(_ view: NSView) -> [NSScrollView] { ((view as? NSScrollView).map { [$0] } ?? []) + view.subviews.flatMap(all) }
        let widest = all(host).max { ($0.documentView?.frame.width ?? 0) < ($1.documentView?.frame.width ?? 0) }
        guard let pages = widest, let wide = Optional(pages.contentView.bounds.width), wide > 0 else { check(false, "there are no pages"); return }
        let at = { pages.contentView.bounds.minX / wide }
        let there = { (what: String) in check(abs(at() - Double(chosen.place)) < 0.02, "\(what): the pages are at \(at()), the game at \(chosen.place)") }
        there("opened")
        chosen.show(chosen.games[0].id); rest(1.5); there("the first game")
        chosen.step(1); rest(0.15); chosen.step(1); rest(1.5); there("two quick steps")
        check(chosen.place == 2, "two steps lead to the third game")
        if Older.pretended {
            let tell = { (name: Notification.Name) in NotificationCenter.default.post(name: name, object: pages) }
            let move = { (to: Double) in pages.contentView.scroll(to: NSPoint(x: to * wide, y: 0)); pages.reflectScrolledClipView(pages.contentView); rest(0.03) }
            tell(NSScrollView.willStartLiveScrollNotification)
            for step in 1...7 { move(2 + Double(step) / 10) }
            rest(0.5)
            check(chosen.place == 3 && abs(at() - 2.7) < 0.02, "fingers that rest between two games hold the pages: \(at()), \(chosen.place)")
            tell(NSScrollView.didEndLiveScrollNotification); rest(1.5); there("the fingers are gone")
            for step in 1...7 { move(3 - Double(step) / 10); tell(NSScrollView.didLiveScrollNotification) }
            rest(1.5); there("a mouse's wheel")
            check(chosen.place == 2, "the wheel leads back to the third game")
        }
        print("ok      the pages and the chosen game stay together")
    }

    private static func check(_ good: Bool, _ what: String) { if !good { print("FAILED  \(what)"); exit(1) } }
}
