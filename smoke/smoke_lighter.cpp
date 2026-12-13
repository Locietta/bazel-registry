import lighter.core;
import lighter.async;
import lighter.http;
import loia.core;
import loia.text;

namespace {

using namespace lighter;

Task<void, Error> smoke_timer(bool &fired) {
    auto timer = Timer::create();
    timer.start(loia::Duration::ms(2));
    co_await timer.wait().or_fail();
    fired = true;
}

Task<> smoke_http_loopback(bool &ok) {
    auto bound = Tcp::listen("127.0.0.1", 0);
    lighter::check(static_cast<bool>(bound), "loopback listen failed");
    auto listener = loia::move(*bound);
    auto port = Tcp::local_port(listener);
    lighter::check(static_cast<bool>(port), "failed to query listener port");

    auto server = [&]() -> Task<> {
        auto accepted = co_await listener.accept();
        lighter::check(static_cast<bool>(accepted), "accept failed");
        listener = {};
        auto conn = loia::move(*accepted);
        auto req = co_await conn.read();
        lighter::check(static_cast<bool>(req), "read failed");
        loia::StrView reply =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/plain\r\n"
            "Content-Length: 2\r\n"
            "Connection: close\r\n"
            "\r\n"
            "ok";
        auto wrote = co_await conn.write(loia::Span<const char>(reply.data(), reply.size()));
        lighter::check(static_cast<bool>(wrote), "write failed");
    };

    auto client_task = [&]() -> Task<> {
        http::Client client;
        auto res = co_await client.on().get(loia::format("http://127.0.0.1:{}/ping", *port)).send();
        lighter::check(static_cast<bool>(res), "http get failed");
        lighter::check(res->status == 200 && res->text() == "ok", "unexpected http response");
        ok = true;
    };

    co_await WhenAll(server(), client_task());
}

} // namespace

int main() {
    EventLoop loop;
    bool timer_fired = false;
    bool http_ok = false;

    loop.schedule(smoke_timer(timer_fired));
    loop.schedule(smoke_http_loopback(http_ok));
    loop.run();

    lighter::check(timer_fired, "timer did not fire");
    lighter::check(http_ok, "loopback http failed");
    return 0;
}
