import SwiftUI
import UniformTypeIdentifiers

/// A file that the player is holding over the window.
struct Held: Equatable {
    let good: Bool, words: String, check: Bool

    @MainActor init?(_ maker: Maker, checking: Bool) {
        guard let file = (NSPasteboard(name: .drag).readObjects(forClasses: [NSURL.self]) as? [URL])?.first, file.pathExtension != "app" else { return nil }
        let folder = (try? file.resourceValues(forKeys: [.isDirectoryKey]))?.isDirectory == true
        let kind = file.pathExtension.lowercased(), only = ["rar", "7z", "iso", "bin", "msi", "cab"].contains(kind) // can be looked at, not made
        good = folder || only || ["zip", "exe"].contains(kind)
        words = !good ? "That is not a folder, .zip or .exe" : only || checking ? "Let go to check \(file.lastPathComponent)"
            : maker.working != nil ? "Let go to add \(file.lastPathComponent) to the queue" : "Let go to add \(file.lastPathComponent)"
        check = only || checking
    }
}

struct MainView: View {
    @ObservedObject var library: Library
    @ObservedObject var maker: Maker
    @ObservedObject var chosen: Chosen
    @State private var held: Held?
    @State private var pointer = Pointer()
    @State private var flow = Flow()
    @State private var near = false
    @State private var page = ScrollPosition()
    @State private var swiping = false // the player's fingers move the pages, not the app
    @Namespace private var space
    @FocusState private var focused: Bool

    var body: some View {
        ZStack {
            Backdrop(games: chosen.games, library: library, flow: flow)
            HStack(spacing: 0) {
                Rail(chosen: chosen, works: chosen.works, maker: maker, diary: chosen.diary)
                ZStack { content }.frame(maxWidth: .infinity, maxHeight: .infinity).coordinateSpace(.named("page"))
            }
            .disabled(chosen.welcoming).accessibilityHidden(chosen.welcoming)
            .blur(radius: covered ? 14 : 0).opacity(covered ? 0.35 : 1).animation(Motion.settle, value: covered)
            .ignoresSafeArea(edges: .top)
            Peek(library: library, chosen: chosen, space: space).zIndex(1)
            if covered, let held { welcome(held).transition(.opacity).zIndex(2) }
            VStack(spacing: 10) {
                if let removed = chosen.removed { undo(removed) }
                if let note = chosen.note { Text(note).font(Look.label()).padding(.horizontal, 20).frame(height: 44).glassEffect(.regular, in: .capsule).transition(slide) }
            }
            .frame(maxHeight: .infinity, alignment: .top).padding(.top, -14).padding(.leading, Rail.width) // in the row of the window's own buttons.zIndex(3)
            if chosen.welcoming { Welcome(chosen: chosen, mac: chosen.mac).transition(.opacity).zIndex(4) }
        }
        .animation(Motion.settle, value: held)
        .foregroundStyle(Look.cream)
        .preferredColorScheme(.dark)
        .environment(pointer)
        .onContinuousHover(coordinateSpace: .global) { if case .active(let place) = $0 { pointer.place = place } else { pointer.place = nil } }
        .onDrop(of: [.fileURL], delegate: Catcher(held: $held, pointer: pointer, maker: maker, chosen: chosen))
        .focusable().focusEffectDisabled().focused($focused).onAppear { focused = true }
        .onKeyPress(.leftArrow) { chosen.page == .game ? { chosen.step(-1); return .handled }() : .ignored }
        .onKeyPress(.rightArrow) { chosen.page == .game ? { chosen.step(1); return .handled }() : .ignored }
        .onKeyPress(.space) { chosen.peek(!chosen.peeking); return .handled }
        .onExitCommand { chosen.back() }
        .onChange(of: chosen.id) { chosen.peek(false); Touch.snap() }
        .onReceive(maker.$working) { if let id = $0, !id.isEmpty { chosen.show(id) } } // a dropped copy, once recognised
        .onChange(of: chosen.page) { if chosen.page != .library { focused = true } } // the library takes the keys itself
        .sheet(item: $chosen.rating) { game in HowItRunsView(game: game, chosen: chosen) { chosen.rating = nil }.preferredColorScheme(.dark) }
        .alert(maker.trouble?.text ?? "", isPresented: Binding(get: { maker.trouble != nil && maker.trouble?.game == nil }, set: { if !$0 { maker.trouble = nil } })) {
            if maker.trouble?.mac == true { Button("Check my Mac") { chosen.go(.mac) } }
            Button("OK") {}
        } message: { Text(maker.trouble?.detail ?? "") }
        .alert("\(chosen.stuck?.title ?? "The game") does not answer", isPresented: Binding(get: { chosen.stuck != nil }, set: { if !$0 { chosen.stuck = nil } }), presenting: chosen.stuck) { game in
            Button("Force it to quit", role: .destructive) { chosen.force(game) }
            Button("Wait", role: .cancel) {}
        } message: { _ in Text("It was asked to quit and is still open. It may be asking you something. Forcing it loses anything you have not saved in the game.") }
        .alert("That did not work", isPresented: Binding(get: { chosen.problem != nil }, set: { if !$0 { chosen.problem = nil } })) {
            Button("OK") {}
        } message: { Text(chosen.problem ?? "") }
    }

    /// The porthole comes to the middle for a held file, unless one is in view already.
    private var covered: Bool {
        guard held != nil else { return false }
        if chosen.page == .check { return chosen.report != nil }
        return chosen.page != .game || chosen.game.map { library.apps[$0.id] != nil } ?? true || maker.working != nil
    }

    @ViewBuilder private var content: some View {
        switch chosen.page {
        case .library: LibraryView(library: library, maker: maker, chosen: chosen, diary: chosen.diary).transition(.opacity)
        case .check: CheckView(chosen: chosen, diary: chosen.diary).transition(.opacity)
        case .activity: ActivityView(chosen: chosen, works: chosen.works, maker: maker, diary: chosen.diary).transition(.opacity)
        case .mac: CheckMacView(chosen: chosen, mac: chosen.mac).transition(.opacity)
        case .game:
            VStack(spacing: 0) {
                bar
                pages
                Shelf(library: library, maker: maker, chosen: chosen)
            }
            .transition(Motion.still ? .opacity : .scale(scale: 0.35, anchor: chosen.from).combined(with: .opacity))
        }
    }

    private var bar: some View {
        HStack(spacing: 12) {
            Button { chosen.go(.library) } label: { Label("Library", systemImage: "chevron.left") }.buttonStyle(GlassButton(height: 36))
            Spacer()
            if let game = chosen.game, library.apps[game.id] != nil {
                Choice(values: Tab.allCases.map { ($0, $0.rawValue) }, value: $chosen.tab).transition(.opacity)
            }
        }
        .padding(.leading, 28).padding(.trailing, 28).padding(.top, 14)
        .frame(height: 58)
        .animation(Motion.settle, value: chosen.id)
    }

    /// Two fingers on the trackpad move from game to game.
    private var pages: some View {
        GeometryReader { room in
            ScrollView(.horizontal, showsIndicators: false) {
                HStack(spacing: 0) {
                    ForEach(chosen.games) { game in
                        GameView(game: game, library: library, maker: maker, chosen: chosen, held: held, space: space)
                            .frame(width: room.size.width, height: room.size.height)
                    }
                }
                .scrollTargetLayout()
            }
            .scrollTargetBehavior(.viewAligned(limitBehavior: .always))
            .scrollPosition($page)
            .onScrollPhaseChange { _, phase in
                swiping = phase == .tracking || phase == .interacting || phase == .decelerating
                if phase == .idle, abs(flow.at - Double(chosen.place)) > 0.01 { withAnimation(Motion.settle) { go(room.size.width) } } // two quick steps
            }
            .onScrollGeometryChange(for: Double.self) { $0.containerSize.width > 0 ? $0.contentOffset.x / $0.containerSize.width : 0 } action: { flow.at = $1; if swiping { turn(to: $1) } }
            .onAppear { go(room.size.width) }
            .onChange(of: chosen.id) { if !swiping { withAnimation(Motion.settle) { go(room.size.width) } } }
            .onChange(of: room.size.width) { go($1) } // the same game while the window is resized
        }
        .overlay {
            HStack {
                arrow("chevron.left", "Previous game", chosen.hasPrevious) { chosen.step(-1) }
                Spacer()
                arrow("chevron.right", "Next game", chosen.hasNext) { chosen.step(1) }
            }
            .padding(.horizontal, 4)
        }
        .onHover { near = $0 }
    }

    private func go(_ width: CGFloat) { page.scrollTo(x: Double(chosen.place) * width) }
    private func turn(to at: Double) {
        let index = Int(at.rounded())
        if chosen.games.indices.contains(index) { chosen.show(chosen.games[index].id) }
    }

    /// For a mouse, which cannot swipe.
    private func arrow(_ symbol: String, _ name: String, _ there: Bool, _ go: @escaping () -> Void) -> some View {
        Button(action: go) { Image(systemName: symbol) }
            .buttonStyle(GlassButton(height: 36, round: true)).help(name).accessibilityLabel(name)
            .opacity(near && there ? 1 : 0).disabled(!there).animation(Motion.quick, value: near && there)
    }

    private func welcome(_ held: Held) -> some View {
        VStack(spacing: 26) {
            Porthole(size: 260, mood: held.good ? .eager : .busy)
            Text(held.words).font(Look.title(24)).multilineTextAlignment(.center).lineLimit(3).frame(maxWidth: 560)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity).allowsHitTesting(false)
    }

    private func undo(_ removed: Chosen.Removed) -> some View {
        HStack(spacing: 14) {
            Text("\(removed.game.title) is in the Trash. Your saved games are kept.").font(Look.label())
            Button("Put it back") { chosen.putBack() }.keyboardShortcut("z").buttonStyle(MainButton()).scaleEffect(0.82).padding(.horizontal, -8)
        }
        .padding(.leading, 20).padding(.trailing, 8).frame(height: 52)
        .glassEffect(.regular, in: .capsule).transition(slide)
    }
    private var slide: AnyTransition { Motion.still ? .opacity : .move(edge: .top).combined(with: .opacity) }
}

/// Takes files over the whole window, and lets the cat watch them.
private struct Catcher: DropDelegate {
    @Binding var held: Held?
    let pointer: Pointer, maker: Maker, chosen: Chosen

    func validateDrop(info: DropInfo) -> Bool { MainActor.assumeIsolated { Held(maker, checking: chosen.page == .check) != nil } }
    func dropEntered(info: DropInfo) { MainActor.assumeIsolated { held = Held(maker, checking: chosen.page == .check); chosen.peek(false) } }
    func dropUpdated(info: DropInfo) -> DropProposal? {
        MainActor.assumeIsolated { pointer.place = info.location }
        return DropProposal(operation: held?.good == true ? .copy : .forbidden)
    }
    func dropExited(info: DropInfo) { held = nil }
    func performDrop(info: DropInfo) -> Bool {
        let good = held?.good == true, check = held?.check == true
        held = nil
        guard good, let one = info.itemProviders(for: [.fileURL]).first else { return false }
        _ = one.loadObject(ofClass: URL.self) { url, _ in
            if let url { Task { @MainActor in check ? chosen.check(url) : chosen.add(url) } }
        }
        return true
    }
}
