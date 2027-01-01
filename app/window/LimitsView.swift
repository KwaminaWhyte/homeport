import SwiftUI

/// Help > What Homeport Cannot Do. Each line is from README.md, app/README.md and docs/: change them together.
struct Limit: Identifiable {
    let symbol: String, title: String, text: String
    var id: String { title }

    static let never = [
        Limit(symbol: "lock.fill", title: "Games with copy protection",
              text: "A program that is locked or packed cannot be read, so it cannot be converted. Only plain UPX packing is opened. The same game sold without protection may work."),
        Limit(symbol: "shield.lefthalf.filled", title: "Anti-cheat",
              text: "It is made for Windows itself and is left out. A game that insists on it does not start, and servers that ask for it will not let you in."),
        Limit(symbol: "chevron.left.forwardslash.chevron.right", title: "Games made with .NET",
              text: "They hold no machine code to convert. Many XNA games are made this way, and many Unity games. Of the Unity ones, Homeport can make some that were built with Unity 2021.3, 2022.3 or 6000.0. For the others, look for a Mac version."),
        Limit(symbol: "clock.arrow.circlepath", title: "DOS, Windows 3.1 and arcade games",
              text: "Homeport converts games for Windows 95 and later. For DOS games there is DOSBox, and for many arcade games MAME. Both are free and run on a Mac."),
    ]
    static let lacking = [
        Limit(symbol: "cube.transparent", title: "Vulkan in 32-bit games, and OpenGL after 4.1", text: "Homeport has Vulkan for 64-bit games only. OpenGL goes as far as macOS has it."),
        Limit(symbol: "books.vertical.fill", title: "Some of Microsoft's libraries",
              text: "Their terms do not allow Homeport to convert them, so it brings its own. It does not have all of them yet. A game that needs another one is not made, and Homeport says which one it is."),
        Limit(symbol: "puzzlepiece.extension.fill", title: "Some calls to Windows", text: "Windows is very large, and Homeport has the parts that games asked for so far. A game that needs another one stops there. Its page then says why."),
    ]
    static let unproven = [
        Limit(symbol: "eye.slash.fill", title: "Most games were tested without a window", text: "They ran hidden, with their pictures looked at afterwards. Sound, controllers, full screen and speed were tried with few of them."),
        Limit(symbol: "checklist", title: "Ready to play is no promise", text: "It means that the game was made here and showed its first picture. It does not mean that somebody played it to the end. What is known about a game is on its page."),
        Limit(symbol: "desktopcomputer", title: "Other Macs", text: "Homeport needs macOS \(MacCheck.least) and a Mac with Apple silicon. The games it makes are built for macOS 15 and later. Most were only tried on macOS 27; on macOS 15 it was one small game."),
    ]
}

struct LimitsView: View {
    @ObservedObject var chosen: Chosen

    var body: some View {
        VStack(spacing: 0) {
            Heading(title: "What Homeport cannot do", words: "Better to know before you spend an evening on it.") {
                Button("Check a game") { chosen.go(.check) }.buttonStyle(GlassButton(height: 38)).help("See which of these your copy has")
            }
            ScrollView {
                VStack(alignment: .leading, spacing: 24) {
                    part("It does not run", Limit.never)
                    part("Not there yet", Limit.lacking)
                    part("Not proven", Limit.unproven)
                    Text("Check a game reads your copy and says which of these it has. It does not run anything, and nothing leaves your Mac.")
                        .font(.system(size: 13)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true).padding(.leading, 6)
                }
                .frame(maxWidth: 820, alignment: .leading)
                .padding(.horizontal, 28).padding(.top, 14).padding(.bottom, 34).frame(maxWidth: .infinity, alignment: .leading)
            }
            .fading()
        }
    }

    private func part(_ title: String, _ limits: [Limit]) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(title).font(Look.label(13)).foregroundStyle(Look.quiet).padding(.leading, 6).accessibilityAddTraits(.isHeader)
            VStack(spacing: 0) {
                ForEach(limits) { limit in
                    HStack(alignment: .top, spacing: 16) {
                        Image(systemName: limit.symbol).font(.system(size: 17)).foregroundStyle(Look.quiet).frame(width: 26, height: 22).accessibilityHidden(true)
                        VStack(alignment: .leading, spacing: 3) {
                            Text(limit.title).font(Look.label(15))
                            Text(limit.text).font(.system(size: 13)).lineSpacing(2).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true).textSelection(.enabled)
                        }
                        Spacer(minLength: 0)
                    }
                    .padding(16).accessibilityElement(children: .combine)
                    if limit.id != limits.last?.id { Rectangle().fill(Look.edge).frame(height: 1).padding(.leading, 58) }
                }
            }
            .panel()
        }
    }
}
