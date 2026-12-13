#include "Services/Auth/LoopbackLandingPage.h"

namespace
{
    // Self-contained: no network, no scripts, so it renders the same offline
    // and leaks nothing. Non-ASCII text is written as HTML entities, so the
    // page is the same bytes whatever the compiler's source charset.
    constexpr std::string_view PageTemplate = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Halo</title>
<style>
  :root { color-scheme: dark; --accent: #ff8552; --ink2: rgba(255,255,255,.8); --ink3: rgba(255,255,255,.62); --stroke: rgba(255,255,255,.1); --tone: {{TONE}}; }
  * { box-sizing: border-box; }
  html, body { height: 100%; margin: 0; }
  body {
    display: grid; place-items: center; padding: 24px; overflow: hidden;
    background: #0b0c10; color: #fff;
    font-family: 'Segoe UI Variable Text', 'Segoe UI', system-ui, sans-serif;
  }
  .glow { position: fixed; pointer-events: none; border-radius: 50%; }
  .glow-a { left: -20vw; top: -30vh; width: 70vw; height: 70vh; background: radial-gradient(closest-side, rgba(96,205,255,.16), transparent); }
  .glow-b { right: -20vw; bottom: -30vh; width: 70vw; height: 70vh; background: radial-gradient(closest-side, rgba(76,194,255,.12), transparent); }
  .ring {
    position: fixed; left: 50%; top: 50%; width: min(980px, 120vw); height: 320px; margin: -160px 0 0 calc(min(980px, 120vw) / -2);
    border-radius: 50%; border: 2px solid rgba(96,205,255,.28);
    box-shadow: 0 0 60px rgba(76,194,255,.18), inset 0 0 40px rgba(76,194,255,.1);
    transform: rotate(-10deg); pointer-events: none;
  }
  .card {
    position: relative; width: min(440px, 100%); padding: 30px 34px 22px; text-align: center;
    border: 1px solid var(--stroke); border-radius: 28px;
    background: linear-gradient(180deg, rgba(26,28,35,.82), rgba(18,20,26,.9));
    backdrop-filter: blur(26px) saturate(1.4);
    box-shadow: 0 40px 90px rgba(0,0,0,.55), 0 10px 26px rgba(0,0,0,.35), inset 0 1px 0 rgba(255,255,255,.09);
    animation: rise .6s cubic-bezier(.2,.8,.2,1) both;
  }
  @keyframes rise { from { opacity: 0; transform: translateY(12px); } to { opacity: 1; transform: none; } }
  .meta { display: flex; align-items: center; justify-content: space-between; font: 500 11px/1 ui-monospace, 'Cascadia Mono', Consolas, monospace; letter-spacing: .14em; color: var(--ink3); }
  .brand { display: flex; align-items: center; gap: 8px; color: #fff; }
  .badge {
    width: 64px; height: 64px; margin: 30px auto 0; border-radius: 50%;
    display: grid; place-items: center; color: var(--tone);
    background: color-mix(in srgb, var(--tone) 14%, transparent);
    box-shadow: 0 0 0 1px color-mix(in srgb, var(--tone) 40%, transparent), 0 0 34px color-mix(in srgb, var(--tone) 30%, transparent);
    animation: pop .5s cubic-bezier(.2,.8,.2,1) .15s both;
  }
  @keyframes pop { from { opacity: 0; transform: scale(.6); } to { opacity: 1; transform: none; } }
  h1 { margin: 22px 0 0; font: 800 40px/1.05 'Segoe UI Variable Display', 'Segoe UI', sans-serif; letter-spacing: -.03em; }
  h1 span { display: block; color: var(--accent); font-style: italic; font-weight: 700; }
  p { margin: 14px auto 0; max-width: 34ch; font: 400 13.5px/1.65 ui-monospace, 'Cascadia Mono', Consolas, monospace; color: var(--ink2); }
  .status { display: flex; align-items: center; justify-content: center; gap: 8px; margin-top: 22px; font: 500 11px/1 ui-monospace, 'Cascadia Mono', Consolas, monospace; letter-spacing: .14em; color: var(--ink3); }
  .dot { width: 7px; height: 7px; border-radius: 50%; background: var(--tone); box-shadow: 0 0 10px var(--tone); }
  .foot { margin-top: 24px; padding-top: 16px; border-top: 1px solid rgba(255,255,255,.07); justify-content: center; }
  @media (prefers-reduced-motion: reduce) { .card, .badge { animation: none; } }
</style>
</head>
<body>
  <div class="glow glow-a"></div>
  <div class="glow glow-b"></div>
  <div class="ring"></div>
  <main class="card">
    <div class="meta">
      <span class="brand">
        <svg width="16" height="16" viewBox="0 0 64 64" aria-hidden="true"><defs><linearGradient id="ember" x1="0" y1="7" x2="0" y2="57" gradientUnits="userSpaceOnUse"><stop offset="0" stop-color="#ffb347"/><stop offset=".5" stop-color="#ff6a3d"/><stop offset="1" stop-color="#e5484d"/></linearGradient></defs><path d="M5 34 A27 9.5 0 0 1 59 34" transform="rotate(-16 32 34)" fill="none" stroke="#a31d1d" stroke-width="7" stroke-linecap="round"/><rect x="13" y="7" width="12" height="50" rx="6" fill="url(#ember)"/><rect x="39" y="7" width="12" height="50" rx="6" fill="url(#ember)"/><path d="M5 34 A27 9.5 0 0 0 59 34" transform="rotate(-16 32 34)" fill="none" stroke="#1a1c23" stroke-width="10"/><path d="M5 34 A27 9.5 0 0 0 59 34" transform="rotate(-16 32 34)" fill="none" stroke="#a31d1d" stroke-width="7" stroke-linecap="round"/></svg>
        HALO
      </span>
      <span>MEDIA CENTER</span>
    </div>
    <div class="badge" aria-hidden="true">{{ICON}}</div>
    <h1>{{HEADING}}<span>{{ACCENT}}</span></h1>
    <p>{{BODY}}</p>
    <div class="status"><span class="dot" aria-hidden="true"></span>{{STATUS}}</div>
    <div class="meta foot">&copy; 2026 LAST PROJECTS &amp; SHY</div>
  </main>
</body>
</html>
)HTML";

    constexpr std::string_view CheckIcon =
        R"(<svg width="28" height="28" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"><path d="M5 12.5l4.5 4.5L19 7.5"/></svg>)";
    constexpr std::string_view CrossIcon =
        R"(<svg width="26" height="26" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round"><path d="M7 7l10 10M17 7L7 17"/></svg>)";

    void ReplaceAll(std::string& text, std::string_view placeholder, std::string_view value)
    {
        std::size_t position = 0;
        while ((position = text.find(placeholder, position)) != std::string::npos)
        {
            text.replace(position, placeholder.size(), value);
            position += value.size();
        }
    }
}

namespace HaloDesktop::Services::Auth
{
    bool CallbackReportsError(std::string_view requestPath) noexcept
    {
        auto const question = requestPath.find('?');
        if (question == std::string_view::npos)
        {
            return false;
        }
        auto query = requestPath.substr(question + 1);
        while (true)
        {
            auto const ampersand = query.find('&');
            auto const pair = query.substr(0, ampersand);
            if (pair == "error" || pair.starts_with("error="))
            {
                return true;
            }
            if (ampersand == std::string_view::npos)
            {
                return false;
            }
            query.remove_prefix(ampersand + 1);
        }
    }

    std::string LoopbackLandingPage(std::string_view requestPath)
    {
        auto const failed = CallbackReportsError(requestPath);
        std::string page{ PageTemplate };
        ReplaceAll(page, "{{TONE}}", failed ? "#ff99a4" : "#6ccb5f");
        ReplaceAll(page, "{{ICON}}", failed ? CrossIcon : CheckIcon);
        ReplaceAll(page, "{{HEADING}}", failed ? "Sign-in" : "You&rsquo;re signed in");
        ReplaceAll(page, "{{ACCENT}}", failed ? "didn&rsquo;t finish." : "to Halo.");
        ReplaceAll(
            page,
            "{{BODY}}",
            failed
                ? "Nothing was signed in. Head back to Halo to try again, or keep using it without an account."
                : "Halo carries on by itself. You can close this tab and head back to the app.");
        ReplaceAll(page, "{{STATUS}}", "RETURN TO HALO");
        return page;
    }

    std::string LoopbackLandingResponse(std::string_view requestPath)
    {
        auto const page = LoopbackLandingPage(requestPath);
        return std::string{ "HTTP/1.1 200 OK\r\ncontent-type: text/html; charset=utf-8\r\ncache-control: no-store\r\ncontent-length: " }
            + std::to_string(page.size())
            + "\r\nconnection: close\r\n\r\n"
            + page;
    }
}
