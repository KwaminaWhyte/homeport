import SwiftUI

/// At most so many pictures a second. Offered are only the numbers that come out exactly on this display.
struct LimitRow: View {
    @Binding var limit: Int?
    var display = NSScreen.main?.maximumFramesPerSecond ?? 60

    var body: some View {
        let offered = FrameLimit.offered(display), other = limit.flatMap { offered.contains($0) ? nil : $0 } // set by hand, or for another display
        HStack(alignment: .center, spacing: 16) {
            VStack(alignment: .leading, spacing: 2) {
                Text("Pictures a second").font(.system(size: 14))
                Text(other.map(words) ?? "Draws at most this many pictures a second.").font(.system(size: 12)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
            }
            Spacer(minLength: 0)
            Menu(limit.map(String.init) ?? "No limit") {
                Picker("Pictures a second", selection: $limit) {
                    Text("No limit").tag(Int?.none)
                    ForEach(offered + (other.map { [$0] } ?? []), id: \.self) { Text(String($0)).tag(Int?.some($0)) }
                }
                .pickerStyle(.inline).labelsHidden()
            }
            .fixedSize().accessibilityLabel("Pictures a second").accessibilityValue(limit.map(String.init) ?? "No limit")
        }
    }

    private func words(_ limit: Int) -> String {
        let shown = FrameLimit.shown(limit, display)
        return limit >= FrameLimit.rate(display) ? "This display shows \(shown) at most, so \(limit) changes nothing here." : shown == limit ? "Draws at most this many pictures a second." : "At \(limit), this display shows about \(shown)."
    }
}
