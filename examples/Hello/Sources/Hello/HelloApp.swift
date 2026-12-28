// Hello: says something in each of the ways an app can, and ends badly when asked. For trying `ios run`.
import SwiftUI
import os
private let log = Logger(subsystem: "com.example.Hello", category: "ui")

@main struct HelloApp: App {
    init() { print("print: started"); NSLog("NSLog: started"); log.notice("Logger: started") }
    var body: some Scene { WindowGroup { ContentView() } }
}
struct ContentView: View {
    @State private var taps = 0
    var body: some View {
        VStack(spacing: 24) {
            Image(systemName: "iphone").font(.system(size: 72)).foregroundStyle(.tint)
            Text("Hello from your PC").font(.largeTitle.bold())
            Button("Tapped \(taps) times") { taps += 1; print("print: tap \(taps)"); log.info("Logger: tap \(taps, privacy: .public)") }.buttonStyle(.borderedProminent)
            Button("Crash", role: .destructive) { crash(at: taps) }.buttonStyle(.bordered)
        }
    }
}
@inline(never) func crash(at i: Int) { let few = [1, 2, 3]; print(few[i + 3]) }
