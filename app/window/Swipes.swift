import SwiftUI

/// The games' pages side by side. Two fingers on the trackpad move from one to the next, and the chosen game follows them.
struct Swipes<Page: View>: View {
    let chosen: Chosen, flow: Flow, width: CGFloat
    @ViewBuilder let page: (Game) -> Page

    var body: some View {
        Group {
            if #available(macOS 15, *), !Older.pretended {
                NewSwipes(chosen: chosen, flow: flow, width: width) { row }
            } else {
                OldSwipes(chosen: chosen, flow: flow, width: width) { row }
            }
        }
        .task(id: chosen.id) { await flow.settle(at: chosen.place, of: chosen.games.count) }
        .onDisappear { flow.leave() }
    }

    private var row: some View {
        let place = chosen.place
        return HStack(spacing: 0) {
            ForEach(Array(chosen.games.enumerated()), id: \.element.id) { index, game in
                Place(index: index, here: index == place, flow: flow) { page(game) }.frame(width: width)
            }
        }
        .scrollTargetLayout()
    }
}

/// Where a page is, or would be.
private struct Place<Page: View>: View {
    let index: Int, here: Bool, flow: Flow
    @ViewBuilder let page: Page
    var body: some View {
        if here || flow.pages.contains(index) { page.transition(.identity) } else { Color.clear }
    }
}

extension Chosen {
    /// `at` is how far the pages have come, in games.
    fileprivate func turn(to at: Double, _ flow: Flow) {
        flow.need([Int(at.rounded(.down)), Int(at.rounded(.up))].filter(games.indices.contains))
        let index = Int(at.rounded())
        if games.indices.contains(index) { show(games[index].id) }
    }
}

@available(macOS 15, *)
private struct NewSwipes<Row: View>: View {
    @ObservedObject var chosen: Chosen
    let flow: Flow, width: CGFloat
    @ViewBuilder let row: Row
    @State private var page = ScrollPosition()
    @State private var swiping = false // the player's fingers move the pages, not the app

    var body: some View {
        ScrollView(.horizontal, showsIndicators: false) { row }
            .scrollTargetBehavior(.viewAligned(limitBehavior: .always))
            .scrollPosition($page)
            .onScrollPhaseChange { _, phase in
                swiping = phase == .tracking || phase == .interacting || phase == .decelerating
                if phase == .idle, abs(flow.at - Double(chosen.place)) > 0.01 { withAnimation(Motion.settle) { go(width) } } // two quick steps
            }
            .onScrollGeometryChange(for: Double.self) { $0.containerSize.width > 0 ? $0.contentOffset.x / $0.containerSize.width : 0 } action: { flow.at = $1; if swiping { chosen.turn(to: $1, flow) } }
            .onAppear { go(width) }
            .onChange(of: chosen.id) { if !swiping { withAnimation(Motion.settle) { go(width) } } }
            .onChange(of: width) { go($1) } // the same game while the window is resized
    }

    private func go(_ width: CGFloat) { page.scrollTo(x: Double(chosen.place) * width) }
}

/// The same for macOS 14, whose scroll views do not say who moves them. AppKit's scroll view underneath does.
private struct OldSwipes<Row: View>: View {
    @ObservedObject var chosen: Chosen
    let flow: Flow, width: CGFloat
    @ViewBuilder let row: Row
    @State private var swiping = false
    @State private var still: Task<Void, Never>?

    var body: some View {
        ScrollViewReader { reader in
            ScrollView(.horizontal, showsIndicators: false) {
                row
                    .background { Fingers { fingers($0, reader) } }
                    .onGeometryChange(for: Double.self) { [width] in width > 0 ? -$0.frame(in: .scrollView).minX / width : 0 } action: { flow.at = $0; if swiping { chosen.turn(to: $0, flow) } }
            }
            .scrollTargetBehavior(.viewAligned(limitBehavior: .always))
            .onAppear { go(reader) }
            .onChange(of: chosen.id) { if !swiping { withAnimation(Motion.settle) { go(reader) } } }
            .onChange(of: width) { Task { go(reader) } } // when the pages have their new width
        }
    }

    private func go(_ reader: ScrollViewProxy) { if let id = chosen.game?.id { reader.scrollTo(id, anchor: .leading) } }

    /// The pages may still glide to their place when the fingers are gone, so a swipe is over when they have come to rest.
    private func fingers(_ down: Bool, _ reader: ScrollViewProxy) {
        still?.cancel()
        swiping = true
        guard !down else { return }
        still = Task {
            var last: Double
            repeat {
                last = flow.at
                try? await Task.sleep(for: .milliseconds(120))
                if Task.isCancelled { return }
            } while flow.at != last
            swiping = false
            if abs(flow.at - Double(chosen.place)) > 0.01 { withAnimation(Motion.settle) { go(reader) } }
        }
    }
}

/// Says when the player's fingers begin to move the scroll view around it (true) and when they are done (false).
private struct Fingers: NSViewRepresentable {
    let told: (Bool) -> Void

    func makeNSView(context: Context) -> Watcher { Watcher() }
    func updateNSView(_ view: Watcher, context: Context) { view.told = told }

    final class Watcher: NSView {
        var told: (Bool) -> Void = { _ in }
        private var down = false

        override func hitTest(_ point: NSPoint) -> NSView? { nil }
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            let center = NotificationCenter.default
            center.removeObserver(self)
            guard window != nil, let scroll = enclosingScrollView else { return }
            center.addObserver(self, selector: #selector(began), name: NSScrollView.willStartLiveScrollNotification, object: scroll)
            center.addObserver(self, selector: #selector(moved), name: NSScrollView.didLiveScrollNotification, object: scroll)
            center.addObserver(self, selector: #selector(ended), name: NSScrollView.didEndLiveScrollNotification, object: scroll)
        }
        @objc private func began() { down = true; told(true) }
        @objc private func moved() { if !down { told(false) } } // a mouse's wheel has no beginning and no end
        @objc private func ended() { down = false; told(false) }
    }
}
