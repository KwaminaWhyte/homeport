import SwiftUI

/// "How does it run?": four answers and a note, then a form in the browser that the player reads and sends.
struct HowItRunsView: View {
    @ObservedObject var chosen: Chosen
    let close: () -> Void
    @State private var answer: HowItRuns
    @FocusState private var writing: Bool

    init(game: Game, chosen: Chosen, answer: HowItRuns? = nil, close: @escaping () -> Void) {
        self.chosen = chosen
        self.close = close
        _answer = State(initialValue: answer ?? HowItRuns(game))
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            Text("How does \(answer.game) run?").font(Look.title(26)).lineLimit(2).fixedSize(horizontal: false, vertical: true).accessibilityAddTraits(.isHeader)
            Text("It opens a report on GitHub, which you can read before you send it.").font(.system(size: 14)).foregroundStyle(Look.quiet).padding(.top, 4)
            VStack(spacing: 6) { ForEach(HowItRuns.Rating.allCases) { choice($0) } }.padding(.top, 18)
            TextField("Note", text: $answer.note, prompt: Text("What works, what does not, and what helped").foregroundStyle(Look.quiet), axis: .vertical)
                .textFieldStyle(.plain).lineLimit(3...5).font(.system(size: 14)).focused($writing).labelsHidden()
                .padding(12).background(Color.white.opacity(0.07), in: RoundedRectangle(cornerRadius: 14, style: .continuous))
                .overlay(RoundedRectangle(cornerRadius: 14, style: .continuous).strokeBorder(writing ? Look.cream.opacity(0.7) : Look.edge)).padding(.top, 12)
            VStack(alignment: .leading, spacing: 4) {
                Text("The form will also say").font(Look.label(12))
                Text(also).font(.system(size: 13)).textSelection(.enabled).fixedSize(horizontal: false, vertical: true)
                if HowItRuns.clean(answer.note).contains("(a file)") { Text("Places of files are taken out of your note.").font(.system(size: 13)) }
            }
            .foregroundStyle(Look.quiet).padding(.top, 14)
            Text("Homeport sends nothing. The form opens on GitHub in your browser: read it, then send it there. You need a GitHub account, and your name there is public.")
                .font(.system(size: 13)).lineSpacing(2).fixedSize(horizontal: false, vertical: true).padding(.top, 14)
            HStack(spacing: 12) {
                Spacer()
                Button("Cancel", action: close).buttonStyle(GlassButton()).keyboardShortcut(.cancelAction)
                Button("Open the form") { open() }.buttonStyle(MainButton()).keyboardShortcut(.defaultAction).disabled(answer.rating == nil)
                    .help(answer.rating == nil ? "Choose how it runs first" : "Opens your browser")
            }
            .padding(.top, 20)
        }
        .padding(26).frame(width: 540).foregroundStyle(Look.cream)
    }

    private var also: String { answer.fields.filter { !["game", "rating", "note"].contains($0.id) && !$0.value.isEmpty }.map { "\($0.name) \($0.value)" }.joined(separator: ", ") }

    private func choice(_ rating: HowItRuns.Rating) -> some View {
        let picked = answer.rating == rating, shape = RoundedRectangle(cornerRadius: 14, style: .continuous)
        return Button { withAnimation(Motion.quick) { answer.rating = rating } } label: {
            HStack(spacing: 12) {
                Image(systemName: rating.symbol).font(.system(size: 17)).foregroundStyle(picked ? Look.ink : color(rating)).frame(width: 24)
                VStack(alignment: .leading, spacing: 1) {
                    Text(rating.rawValue).font(Look.label(14))
                    Text(rating.more).font(.system(size: 12)).foregroundStyle(picked ? Look.ink.opacity(0.75) : Look.quiet)
                }
                Spacer(minLength: 0)
                if picked { Image(systemName: "checkmark").font(.system(size: 13, weight: .bold)) }
            }
            .foregroundStyle(picked ? Look.ink : Look.cream).padding(.horizontal, 14).frame(height: 48).contentShape(shape)
            .background(picked ? Look.cream : Color.white.opacity(0.07), in: shape).overlay(shape.strokeBorder(picked ? .clear : Look.edge))
        }
        .buttonStyle(Lift()).accessibilityElement(children: .ignore).accessibilityLabel("\(rating.rawValue). \(rating.more)").accessibilityAddTraits(picked ? [.isButton, .isSelected] : .isButton)
        .accessibilityAction { answer.rating = rating }
    }
    private func color(_ rating: HowItRuns.Rating) -> Color {
        switch rating { case .well: .green; case .problems: .yellow; case .starts: .orange; case .no: Look.coral }
    }

    private func open() {
        guard let url = answer.url else { return }
        if NSWorkspace.shared.open(url) { chosen.say("The form is in your browser. Read it, then send it there.") } else { chosen.problem = "No browser opened the form. It is at \(HowItRuns.form)." }
        close()
    }
}
