// Checks thread_suspend, thread_resume and thread_get_state, as a garbage collector uses them: ios run tools/checks/Threads ends with THREADS OK
import SwiftUI
import Darwin

// Workers count in plain memory and never allocate, so stopping one cannot leave a lock held.
nonisolated(unsafe) let count = UnsafeMutablePointer<UInt64>.allocate(capacity: 8 * 64)
nonisolated(unsafe) let ports = UnsafeMutablePointer<mach_port_t>.allocate(capacity: 8)

func worker(_ i: Int) {
    ports[i] = pthread_mach_thread_np(pthread_self()); let c = count + i * 64
    if i < 6 { while true { c.pointee &+= 1 } }            // only computes
    while true { c.pointee &+= 1; usleep(200) }            // is in and out of system calls
}
func state(_ p: mach_port_t, _ s: inout arm_thread_state64_t) -> kern_return_t {
    var n = mach_msg_type_number_t(MemoryLayout<arm_thread_state64_t>.size / 4)
    return withUnsafeMutablePointer(to: &s) { $0.withMemoryRebound(to: natural_t.self, capacity: Int(n)) { thread_get_state(p, thread_state_flavor_t(ARM_THREAD_STATE64), $0, &n) } }
}
func check() {
    count.initialize(repeating: 0, count: 8 * 64); ports.initialize(repeating: 0, count: 8)
    for i in 0..<8 { Thread { worker(i) }.start() }
    while (0..<8).contains(where: { ports[$0] == 0 || count[$0 * 64] == 0 }) { usleep(1000) }
    var moved = 0, stuck = 0, bad = 0, nopc = 0, worst = 0.0; let t0 = Date(); var rounds = 0; var before = [UInt64](repeating: 0, count: 8), last = before
    while rounds < 2000 && Date().timeIntervalSince(t0) < 15 {
        let a = mach_absolute_time()
        for i in 0..<8 where thread_suspend(ports[i]) != 0 { bad += 1 }
        let took = Double(mach_absolute_time() - a) / 24000
        for i in 0..<8 { before[i] = count[i * 64] }
        for i in 0..<8 { var s = arm_thread_state64_t(); if state(ports[i], &s) != 0 { bad += 1 } else if s.__pc == 0 || s.__sp == 0 { nopc += 1 } }
        if rounds % 100 == 0 { usleep(3000) }
        for i in 0..<8 where count[i * 64] != before[i] { moved += 1 }
        for i in 0..<8 where thread_resume(ports[i]) != 0 { bad += 1 }
        worst = max(worst, took); rounds += 1
        if rounds % 100 == 0 { usleep(20000); for i in 0..<8 { if count[i * 64] == last[i] { stuck += 1 }; last[i] = count[i * 64] } }
    }
    print("rounds \(rounds) in \(String(format: "%.1f", Date().timeIntervalSince(t0))) s, slowest stop of 8 threads \(String(format: "%.2f", worst)) ms")
    print("moved while stopped \(moved), did not go on \(stuck), refused calls \(bad), empty registers \(nopc)")
    // stopped twice needs two resumes; one resume too many is refused
    let p = ports[0]; thread_suspend(p); thread_suspend(p); thread_resume(p); let x = count[0]; usleep(5000); let y = count[0]; thread_resume(p); usleep(20000)
    print("twice: \(x == y ? "stays" : "MOVED") after one resume, \(count[0] != y ? "goes on" : "STUCK") after two, a third gives \(thread_resume(p))")
    print(moved + stuck + bad + nopc == 0 && x == y && count[0] != y ? "THREADS OK" : "THREADS WRONG")
}
@main struct ThreadsApp: App {
    init() { Thread { check() }.start() }
    var body: some Scene { WindowGroup { Text("Threads") } }
}
