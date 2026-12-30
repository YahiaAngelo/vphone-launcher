// Files, handed to others as ports (XPC does it for every file it sends): each must be closed again when nobody holds its port. `ios run tools/checks/Files` must print FILES OK.
import Foundation
import Old
import SwiftUI

@_silgen_name("fileport_makeport") func makeport(_ fd: Int32, _ port: UnsafeMutablePointer<mach_port_t>) -> Int32
@_silgen_name("fileport_makefd") func makefd(_ port: mach_port_t) -> Int32

func check() -> String {
    var ends: [Int32] = [0, 0]; pipe(&ends)
    for i in 0..<5000 {
        var port: mach_port_t = 0
        if makeport(ends[1], &port) != 0 { return "BAD: no port for file \(i), errno \(errno)" }
        let copy = makefd(port); if copy < 0 { return "BAD: file \(i) did not come back, errno \(errno)" }
        var b = UInt8(i & 255), c: UInt8 = 0
        if write(copy, &b, 1) != 1 || read(ends[0], &c, 1) != 1 || c != b { return "BAD: file \(i) is another one" }
        close(copy); mach_port_deallocate(mach_task_self_, port)
    }
    var port: mach_port_t = 0; _ = makeport(ends[1], &port); close(ends[1]); fcntl(ends[0], F_SETFL, O_NONBLOCK); var c: UInt8 = 0
    if read(ends[0], &c, 1) != -1 || errno != EAGAIN { return "BAD: the pipe ended while a port still holds it" }
    mach_port_deallocate(mach_task_self_, port); usleep(100_000); close(open("/dev/null", O_RDONLY))
    let n = read(ends[0], &c, 1); return n == 0 ? "OK" : "BAD: the pipe does not end (\(n), errno \(errno))"
}

@main struct FilesApp: App {
    @State var said = "…"
    var body: some Scene { WindowGroup { Text(said).onAppear { let q = queue(); said = check(); if q != "OK" { said = q }; if old_word() != "a resource" { said = "BAD: the resource of a package in Objective-C" }; print("FILES", said) } } }
}

// A file with something to read is told of each time a queue is asked, until it was read; and one that is always ready does not hide the others.
func queue() -> String {
    var a: [Int32] = [0, 0], b: [Int32] = [0, 0]; pipe(&a); pipe(&b); let q = kqueue(); var c: UInt8 = 1
    var add = [a[0], b[0]].map { kevent(ident: UInt($0), filter: Int16(EVFILT_READ), flags: UInt16(EV_ADD), fflags: 0, data: 0, udata: nil) }; kevent(q, &add, 2, nil, 0, nil)
    func ask(_ ms: Int) -> (Int32, kevent) { var e = kevent(), t = timespec(tv_sec: 0, tv_nsec: ms * 1_000_000); let n = kevent(q, nil, 0, &e, 1, &t); return (n, e) }
    if ask(0).0 != 0 { return "BAD: ready with nothing in it" }
    write(a[1], &c, 1); for i in 0..<100 { let r = ask(i == 0 ? 500 : 0); if r.0 != 1 || r.1.ident != UInt(a[0]) || r.1.data != 1 { return "BAD: asked \(i + 1) times, \(r.0) events" } }
    write(b[1], &c, 1); usleep(50_000); if Set((0..<4).map { _ in ask(0).1.ident }).count != 2 { return "BAD: one file hides the other" }
    read(a[0], &c, 1); read(b[0], &c, 1); if ask(0).0 != 0 || ask(20).0 != 0 { return "BAD: ready after it was read" }
    write(b[1], &c, 1); if ask(500).1.ident != UInt(b[0]) { return "BAD: no event after a rest" }
    // with EV_CLEAR only new bytes are told of, also while the old ones stay unread (Realm never reads its pipe)
    var p: [Int32] = [0, 0]; pipe(&p); read(b[0], &c, 1)
    var k = kevent(ident: UInt(p[0]), filter: Int16(EVFILT_READ), flags: UInt16(EV_ADD | EV_CLEAR), fflags: 0, data: 0, udata: nil); kevent(q, &k, 1, nil, 0, nil)
    for i in 1...3 { write(p[1], &c, 1); let r = ask(500); if r.0 != 1 || r.1.data != i { return "BAD: new bytes are not told of (\(i): \(r.0) events, \(r.1.data) bytes)" }; if ask(50).0 != 0 { return "BAD: old bytes are told of again" } }
    close(p[0]); close(p[1]); write(b[1], &c, 1)
    read(b[0], &c, 1); close(a[1]); let e = ask(500); if e.0 != 1 || e.1.flags & UInt16(EV_EOF) == 0 || ask(0).1.flags & UInt16(EV_EOF) == 0 { return "BAD: the end is not told" }
    return "OK"
}
