import SwiftUI

/// The page of terms that a Windows installer would show. Homeport opens a package without running it, so the page is shown here, and the
/// package stays closed until the player has answered.
struct TermsView: View {
    let terms: Maker.Terms
    let answer: (Bool) -> Void

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            VStack(alignment: .leading, spacing: 6) {
                Text("Read this first").font(Look.title(24)).accessibilityAddTraits(.isHeader)
                Text("These are the terms in \(terms.name). They are between you and the maker of the game. If you stop, no game is made.")
                    .font(.system(size: 13)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
            }
            ScrollView {
                Text(terms.text).font(.system(size: 13)).lineSpacing(3).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading).padding(16)
            }
            .background(Color.black.opacity(0.22), in: RoundedRectangle(cornerRadius: 14, style: .continuous))
            .clipShape(RoundedRectangle(cornerRadius: 14, style: .continuous))
            .overlay(RoundedRectangle(cornerRadius: 14, style: .continuous).strokeBorder(Look.edge))
            HStack(spacing: 12) {
                Spacer()
                Button("Stop") { answer(false) }.buttonStyle(GlassButton()).keyboardShortcut(.cancelAction)
                Button("I agree") { answer(true) }.buttonStyle(MainButton()) // no key of its own: Return must not agree by accident
            }
        }
        .padding(24).frame(width: 620, height: 560).foregroundStyle(Look.cream).interactiveDismissDisabled()
    }
}
