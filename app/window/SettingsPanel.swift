import SwiftUI

/// How one game shows, sounds and is played. Every change is written at once; the game reads it when it starts or comes to the front.
struct SettingsPanel: View {
    let game: Game
    @ObservedObject var chosen: Chosen
    @ObservedObject var library: Library
    @State private var mine = GameSettings()
    @State private var there = false

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 22) {
                if !library.modern.contains(game.id) { old }
                Group {
                    part("Picture") {
                        row("Show the game in", "A small window is scaled up to fill the screen.") {
                            Choice(values: [(false, "A window"), (true, "Full screen")], value: $mine.full)
                        }
                        row("Smooth the picture", "Softens a small picture when it is scaled up. Off keeps its pixels sharp.") { Toggle("Smooth the picture", isOn: $mine.smooth).labelsHidden().toggleStyle(.switch) }
                        if library.sharpening.contains(game.id) {
                            row("Full sharpness", "Newer games draw every pixel of a sharp display. Turn it off for fewer pixels if a game is slow. It counts from the next time that the game starts.") {
                                Toggle("Full sharpness", isOn: $mine.sharp).labelsHidden().toggleStyle(.switch)
                            }
                        }
                        rate
                        if library.limiting.contains(game.id) { LimitRow(limit: $mine.limit) }
                        newer("Keep the display on", "While the game is open, your Mac does not dim the display or go to sleep by itself.", $mine.awake)
                    }
                    part("Sound") {
                        HStack(spacing: 14) {
                            Image(systemName: mine.volume == 0 ? "speaker.slash.fill" : "speaker.fill").frame(width: 20)
                            Slider(value: Binding(get: { Double(mine.volume) }, set: { mine.volume = Int($0) }), in: 0...100).tint(Look.cream).accessibilityLabel("Volume")
                            Text("\(mine.volume)%").font(Look.label(13).monospacedDigit()).frame(width: 44, alignment: .trailing)
                        }
                    }
                    part("Network") {
                        newer("Play without the network", "The game cannot reach the internet or other computers. It counts from the next time that the game starts.",
                              Binding(get: { !mine.network }, set: { mine.network = !$0 }), library.shutting)
                    }
                    part("Keys") {
                        if mine.keys.isEmpty { Text("Every key does what the game expects. Change one if it is awkward on your keyboard.").font(.system(size: 13)).foregroundStyle(Look.quiet) }
                        ForEach($mine.keys) { $key in
                            HStack(spacing: 10) {
                                KeyField(name: $key.from, hint: "Press a key")
                                Image(systemName: "arrow.right").foregroundStyle(Look.quiet).accessibilityLabel("does what")
                                KeyField(name: $key.to, hint: "The game's key", absent: true)
                                Spacer(minLength: 0)
                                Button { withAnimation(Motion.settle) { mine.keys.removeAll { $0.id == key.id } } } label: { Image(systemName: "minus") }
                                    .buttonStyle(GlassButton(height: 30, round: true)).accessibilityLabel("Remove")
                            }
                        }
                        ViewThatFits(in: .horizontal) {
                            HStack(spacing: 10) { change; ready }
                            VStack(alignment: .leading, spacing: 10) {
                                change
                                HStack(spacing: 10) { ready }
                            }
                        }
                    }
                    part("Controller") {
                        row("Controller buttons press keys", "For games that only know the keyboard. Leave it off for games with controller support of their own.") {
                            Toggle("Controller buttons press keys", isOn: Binding(get: { !mine.pads.isEmpty }, set: { on in withAnimation(Motion.settle) { mine.pads = on ? GameSettings.controller : [] } })).labelsHidden().toggleStyle(.switch)
                        }
                        if !mine.pads.isEmpty {
                            LazyVGrid(columns: [GridItem(.adaptive(minimum: 230), spacing: 18)], alignment: .leading, spacing: 9) {
                                ForEach($mine.pads) { $pad in
                                    HStack {
                                        Text(GameSettings.partNames[pad.from] ?? pad.from).font(.system(size: 13)).lineLimit(1)
                                        Spacer(minLength: 6)
                                        KeyField(name: $pad.to, hint: "Press a key")
                                    }
                                }
                            }
                        }
                    }
                    HStack {
                        Text(chosen.running.contains(game.id) ? "Changes take effect when you go back to the game." : "Saved as you change them.").font(.system(size: 12)).foregroundStyle(Look.quiet)
                        Spacer()
                        Button("Reset all") { withAnimation(Motion.settle) { mine = mine.reset } }.buttonStyle(GlassButton(height: 32)).disabled(mine == mine.reset)
                    }
                }
                .disabled(!library.modern.contains(game.id)).opacity(library.modern.contains(game.id) ? 1 : 0.45)
            }
            .padding(22)
        }
        .scrollBounceBehavior(.basedOnSize)
        .onAppear { mine = GameSettings.read(game.id, library.support); there = true }
        .onChange(of: mine.text) {
            guard there else { return }
            do { try mine.write(game.id, library.support) } catch { chosen.problem = "The settings could not be saved. \(error.localizedDescription)" }
        }
    }

    private var change: some View {
        Button { withAnimation(Motion.settle) { mine.keys.append(.init(from: "", to: "")) } } label: { Label("Change a key", systemImage: "plus") }
            .buttonStyle(GlassButton(height: 32)).disabled(mine.keys.count >= 40).fixedSize()
    }
    /// Sets of keys that are often wanted together. One is offered until any of its keys is in use.
    @ViewBuilder private var ready: some View {
        if !GameSettings.pad.contains(where: { pair in mine.keys.contains { $0.from == pair.0 || $0.to == pair.1 } }) {
            Button("No number pad?") { add(GameSettings.pad) }.buttonStyle(GlassButton(height: 32)).fixedSize().help("I, J, K and L do what 8, 4, 2 and 6 on a number pad do")
        }
        if !GameSettings.wasd.contains(where: { pair in mine.keys.contains { $0.from == pair.0 } }) {
            Button("Move with W A S D") { add(GameSettings.wasd) }.buttonStyle(GlassButton(height: 32)).fixedSize().help("W, A, S and D do what the arrow keys do")
        }
    }
    private func add(_ pairs: [(String, String)]) { withAnimation(Motion.settle) { mine.keys += pairs.map { .init(from: $0.0, to: $0.1) } } }

    /// A game keeps the runner it was made with, and older ones do not read settings.
    private var old: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text("Convert \(game.title) again to use these").font(Look.label(15))
            Text("It was made by an older Homeport, which had no settings. Your saved games are kept.").font(.system(size: 13)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
            HStack(spacing: 10) {
                Button(chosen.renewing(game)) { chosen.renew(game) }.buttonStyle(MainButton())
            }
            .disabled(chosen.works.has(game.id) || chosen.running.contains(game.id)).padding(.top, 2)
        }
        .padding(16).frame(maxWidth: .infinity, alignment: .leading)
        .background(game.color.opacity(0.35), in: RoundedRectangle(cornerRadius: 16, style: .continuous))
    }

    /// A game from before the panel has only the number.
    private var rate: some View {
        let known = library.counting.contains(game.id), panel = library.measuring.contains(game.id)
        return row("Show performance", !known && library.modern.contains(game.id) ? "Convert the game again to use this. It was made by an older Homeport."
                   : panel ? "The frame rate in a corner over the game, or a panel that also shows the processor, graphics and memory. Command-Shift-F goes from one to the next while you play."
                   : "The frame rate in a corner over the game. Command-Shift-F shows or hides it while you play. Convert the game again for a panel with more.") {
            Choice(values: [(GameSettings.Rate.off, "Off"), (.number, "Frame rate")] + (panel ? [(.panel, "Panel")] : []), value: $mine.rate).disabled(!known)
        }
    }

    /// What only games made since version 2 of the settings know, or since the one of `games`.
    private func newer(_ title: String, _ more: String, _ on: Binding<Bool>, _ games: Set<String>? = nil) -> some View {
        let known = (games ?? library.counting).contains(game.id)
        return row(title, known || !library.modern.contains(game.id) ? more : "Convert the game again to use this. It was made by an older Homeport.") {
            Toggle(title, isOn: on).labelsHidden().toggleStyle(.switch).disabled(!known)
        }
    }

    private func part<Content: View>(_ title: String, @ViewBuilder _ content: () -> Content) -> some View {
        VStack(alignment: .leading, spacing: 13) {
            Text(title).font(Look.title(17)).accessibilityAddTraits(.isHeader)
            content()
        }
    }
    private func row<Content: View>(_ title: String, _ more: String, @ViewBuilder _ content: () -> Content) -> some View {
        HStack(alignment: .center, spacing: 16) {
            VStack(alignment: .leading, spacing: 2) {
                Text(title).font(.system(size: 14))
                Text(more).font(.system(size: 12)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
            }
            Spacer(minLength: 0)
            content()
        }
    }
}

/// A key, by pressing it. Names are the ones that SDL gives them.
struct KeyField: View {
    @Binding var name: String
    let hint: String
    var absent = false // offers keys that a small keyboard does not have
    @State private var listening = false
    @State private var ear: Any?

    var body: some View {
        Button { listening ? stop() : listen() } label: {
            Text(listening ? "Press a key" : name.isEmpty ? hint : name).font(Look.label(12)).lineLimit(1)
                .foregroundStyle(listening ? Look.ink : name.isEmpty ? Look.quiet : Look.cream)
                .padding(.horizontal, 11).frame(minWidth: 96).frame(height: 30)
                .background(listening ? AnyShapeStyle(Look.cream) : AnyShapeStyle(Color.white.opacity(0.11)), in: RoundedRectangle(cornerRadius: 8, style: .continuous))
                .overlay(RoundedRectangle(cornerRadius: 8, style: .continuous).strokeBorder(Look.edge)).contentShape(Rectangle())
        }
        .buttonStyle(Lift()).animation(Motion.quick, value: listening)
        .onAppear { if name.isEmpty && hint == "Press a key" { listen() } }
        .onDisappear(perform: stop)
        .accessibilityLabel(name.isEmpty ? hint : name)
        .overlay(alignment: .trailing) {
            if absent {
                Menu {
                    Section("Keys your keyboard may not have") { ForEach(Self.rare, id: \.self) { key in Button(key) { stop(); name = key } } }
                } label: { Image(systemName: "chevron.down").font(.system(size: 10, weight: .semibold)).frame(width: 26, height: 30).contentShape(Rectangle()) }
                    .menuStyle(.button).buttonStyle(.plain).menuIndicator(.hidden).foregroundStyle(Look.quiet).fixedSize().offset(x: 28).help("Choose a key from a list").accessibilityLabel("Choose a key from a list")
            }
        }
        .padding(.trailing, absent ? 28 : 0)
    }
    private static let rare = (0...9).map { "Keypad \($0)" } + ["Keypad +", "Keypad -", "Keypad *", "Keypad /", "Keypad .", "Keypad Enter", "Insert", "Delete", "Home", "End", "PageUp", "PageDown", "Pause"]

    private func listen() {
        stop()
        listening = true
        ear = NSEvent.addLocalMonitorForEvents(matching: [.keyDown, .flagsChanged, .leftMouseDown]) { event in
            if event.type == .leftMouseDown { stop(); return event }
            if event.modifierFlags.contains(.command) { return event }
            if let key = Self.key(event) { name = key; stop() }
            return nil
        }
    }
    private func stop() {
        if let ear { NSEvent.removeMonitor(ear) }
        ear = nil
        listening = false
    }

    private static let special: [UInt16: String] = [
        123: "Left", 124: "Right", 125: "Down", 126: "Up", 36: "Return", 76: "Keypad Enter", 49: "Space", 53: "Escape", 48: "Tab", 51: "Backspace", 117: "Delete", 115: "Home",
        119: "End", 116: "PageUp", 121: "PageDown", 122: "F1", 120: "F2", 99: "F3", 118: "F4", 96: "F5", 97: "F6", 98: "F7", 100: "F8", 101: "F9", 109: "F10", 103: "F11", 111: "F12",
        82: "Keypad 0", 83: "Keypad 1", 84: "Keypad 2", 85: "Keypad 3", 86: "Keypad 4", 87: "Keypad 5", 88: "Keypad 6", 89: "Keypad 7", 91: "Keypad 8", 92: "Keypad 9",
        65: "Keypad .", 67: "Keypad *", 69: "Keypad +", 75: "Keypad /", 78: "Keypad -", 56: "Left Shift", 60: "Right Shift", 59: "Left Ctrl", 62: "Right Ctrl", 58: "Left Alt", 61: "Right Alt"]
    static func key(_ event: NSEvent) -> String? {
        if event.type == .flagsChanged { return event.modifierFlags.isDisjoint(with: [.shift, .control, .option]) ? nil : special[event.keyCode] }
        if let known = special[event.keyCode] { return known }
        guard let typed = event.characters(byApplyingModifiers: []), typed.count == 1, let first = typed.unicodeScalars.first, first.value > 32, first.value != 127 else { return nil }
        return typed.uppercased()
    }
}
