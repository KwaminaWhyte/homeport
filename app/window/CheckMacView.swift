import GameController
import SwiftUI

/// What Homeport needs of this Mac, in plain words. Each thing that is missing has one button. None of them is pressed for the player.
struct CheckMacView: View {
    @ObservedObject var chosen: Chosen
    @ObservedObject var mac: MacLook
    var looks = true // tests/pictures.swift shows made-up facts

    var body: some View {
        VStack(spacing: 0) {
            Heading(title: "Check my Mac", words: "What Homeport needs, and whether it is here. It only looks, and nothing leaves your Mac.") {
                Button { Task { await mac.look() } } label: { Label(mac.looking ? "Looking" : "Look again", systemImage: "arrow.clockwise") }
                    .buttonStyle(GlassButton(height: 38)).disabled(mac.looking).keyboardShortcut("r", modifiers: [.command, .shift])
            }
            if let found = mac.found {
                let items = found.missing + found.items.filter { $0.state != .missing }
                HStack(alignment: .top, spacing: 24) {
                    VStack(alignment: .leading, spacing: 0) {
                        Porthole(size: 120, mood: found.missing.isEmpty ? .glad : .sad)
                        Text(found.title).font(Look.title(27)).fixedSize(horizontal: false, vertical: true).padding(.top, 22).accessibilityAddTraits(.isHeader)
                        Text(found.missing.isEmpty ? "You can add your games." : "Homeport cannot make every game until that is put right.")
                            .font(.system(size: 14)).lineSpacing(2).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true).padding(.top, 6)
                        Button { copy(found) } label: { Label("Copy report", systemImage: "doc.on.doc") }.buttonStyle(GlassButton()).padding(.top, 22)
                    }
                    .frame(width: 250, alignment: .leading)
                    ScrollView {
                        VStack(spacing: 0) {
                            ForEach(items) { item in
                                Row(item: item)
                                if item.id != items.last?.id { Rectangle().fill(Look.edge).frame(height: 1).padding(.leading, 58) }
                            }
                        }
                        .panel()
                    }
                    .scrollBounceBehavior(.basedOnSize)
                }
                .padding(.horizontal, 28).padding(.bottom, 28).frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading).transition(.opacity)
            } else {
                VStack(spacing: 22) {
                    Porthole(size: 170, done: 0, mood: .busy)
                    Text("Looking at your Mac").font(Look.title(22))
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity).padding(.bottom, 60)
            }
        }
        .animation(Motion.settle, value: mac.found)
        .task { if looks { await mac.look() } }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in Task { await mac.look() } } // back from the settings
        .onReceive(NotificationCenter.default.publisher(for: .GCControllerDidConnect)) { _ in Task { await mac.look() } }
        .onReceive(NotificationCenter.default.publisher(for: .GCControllerDidDisconnect)) { _ in Task { await mac.look() } }
    }

    private func copy(_ found: MacCheck) {
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(found.text, forType: .string)
        chosen.say("The report is on the clipboard")
    }

    private struct Row: View {
        let item: MacCheck.Item

        var body: some View {
            let look = look
            HStack(alignment: .center, spacing: 14) {
                Image(systemName: look.symbol).font(.system(size: 18)).foregroundStyle(look.color).frame(width: 26).accessibilityHidden(true)
                VStack(alignment: .leading, spacing: 3) {
                    HStack(spacing: 8) {
                        Text(item.name).font(Look.label(15))
                        if item.state == .missing { Text(look.words).font(Look.label(12)).foregroundStyle(look.color) }
                    }
                    Text(item.words).font(.system(size: 13)).lineSpacing(2).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
                }
                .accessibilityElement(children: .ignore).accessibilityLabel("\(item.name), \(look.words). \(item.words)")
                Spacer(minLength: 8)
                if let fix = item.fix {
                    let button = Button(fix.words) { NSWorkspace.shared.open(fix.place) }.fixedSize().accessibilityHint("For: \(item.name)")
                    if item.state == .missing { button.buttonStyle(MainButton()) } else { button.buttonStyle(GlassButton(height: 32)) }
                }
            }
            .padding(.horizontal, 18).padding(.vertical, 14).frame(maxWidth: .infinity, minHeight: 68, alignment: .leading)
        }

        private var look: (symbol: String, color: Color, words: String) {
            switch item.state {
            case .there: ("checkmark.circle.fill", .green, "There")
            case .missing: ("exclamationmark.triangle.fill", Look.coral, item.id == "disk" ? "Not enough" : item.id == "macos" ? "Too old" : "Missing")
            case .note: ("info.circle.fill", .yellow, "Good to know")
            }
        }
    }
}
