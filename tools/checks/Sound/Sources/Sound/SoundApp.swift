// Sound: plays a pure tone of 1000 Hz for ten seconds with AVAudioPlayer, then one of 500 Hz for five with AVAudioEngine. With IOSRUN_SOUND=FILE at the device's start, tools/checks/sound.py FILE finds the gaps.
import AVFoundation
import SwiftUI

let rate = 48000.0
func tone(_ hz: Double, _ seconds: Double) -> [Float] { (0..<Int(rate * seconds)).map { Float(sin(2 * .pi * hz * Double($0) / rate) * 0.25) } }
func wav(_ s: [Float]) -> Data {                                                 // 16 bits, one channel
    var d = Data(); func put<T: FixedWidthInteger>(_ v: T) { withUnsafeBytes(of: v.littleEndian) { d.append(contentsOf: $0) } }
    d.append(contentsOf: Array("RIFF".utf8)); put(UInt32(36 + s.count * 2)); d.append(contentsOf: Array("WAVEfmt ".utf8)); put(UInt32(16)); put(UInt16(1)); put(UInt16(1)); put(UInt32(rate)); put(UInt32(rate) * 2); put(UInt16(2)); put(UInt16(16))
    d.append(contentsOf: Array("data".utf8)); put(UInt32(s.count * 2)); for x in s { put(Int16(x * 32767)) }
    return d
}
@main struct SoundApp: App { var body: some Scene { WindowGroup { ContentView() } } }
struct ContentView: View {
    @State private var state = "…"
    var body: some View { Text(state).font(.largeTitle).task { do { try await play() } catch { state = "SOUND BAD: \(error)"; print(state) } } }
    func play() async throws {
        try AVAudioSession.sharedInstance().setCategory(.playback); try AVAudioSession.sharedInstance().setActive(true)
        let p = try AVAudioPlayer(data: wav(tone(1000, 10))); state = "1000 Hz"; guard p.play() else { throw CocoaError(.featureUnsupported) }
        while p.isPlaying { try await Task.sleep(for: .milliseconds(100)) }
        try await Task.sleep(for: .seconds(1)); state = "500 Hz"
        let e = AVAudioEngine(), n = AVAudioPlayerNode(), f = AVAudioFormat(standardFormatWithSampleRate: rate, channels: 1)!, s = tone(500, 5), b = AVAudioPCMBuffer(pcmFormat: f, frameCapacity: AVAudioFrameCount(s.count))!
        b.frameLength = b.frameCapacity; for i in s.indices { b.floatChannelData![0][i] = s[i] }
        e.attach(n); e.connect(n, to: e.mainMixerNode, format: f); try e.start(); n.play(); await n.scheduleBuffer(b, at: nil, options: [], completionCallbackType: .dataPlayedBack)
        e.stop(); state = "SOUND PLAYED"; print(state)
    }
}
