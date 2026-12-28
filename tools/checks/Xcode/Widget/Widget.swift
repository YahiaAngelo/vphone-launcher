import SwiftUI
import WidgetKit

struct Entry: TimelineEntry { let date: Date }
struct Provider: TimelineProvider {
    func placeholder(in context: Context) -> Entry { Entry(date: .now) }
    func getSnapshot(in context: Context, completion: @escaping (Entry) -> Void) { completion(Entry(date: .now)) }
    func getTimeline(in context: Context, completion: @escaping (Timeline<Entry>) -> Void) { completion(Timeline(entries: [Entry(date: .now)], policy: .never)) }
}
@main struct ClassicWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: "Classic", provider: Provider()) { e in
            VStack { Text("Ready").font(.title.bold()); Text(e.date, style: .time) }.containerBackground(.orange.gradient, for: .widget)
        }.configurationDisplayName("Classic").description("Says Ready.").supportedFamilies([.systemSmall])
    }
}
