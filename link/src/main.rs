//! gta-link, from a console:
//!   gta-link host <folder> [game 127.0.0.1:4499] [GodEye 127.0.0.1:9999]   prints the invite code and stays on
//!   gta-link join <code> <name> [key file] [GodEye's local port]           prints the local ports and stays on
use gta_link::{host::*, join::*};
use std::{sync::Arc, time::Duration};

#[tokio::main]
async fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    let arg = |i: usize, d: &str| a.get(i).cloned().unwrap_or(d.into());
    let r = match arg(0, "").as_str() {
        "host" => host(arg(1, "."), arg(2, "127.0.0.1:4499"), arg(3, "127.0.0.1:9999")).await,
        "join" => join(arg(1, ""), arg(2, "friend"), arg(3, "link.key"), arg(4, "9999")).await,
        _ => Err("gta-link host <folder> [game address] [GodEye address] | gta-link join <code> <name> [key file] [web port]".into()),
    };
    if let Err(e) = r { eprintln!("{e}"); std::process::exit(1); }
}
async fn host(dir: String, game: String, web: String) -> Result<(), String> {
    let game = game.parse().map_err(|e| format!("{game}: {e}"))?;
    let handler: WebHandler = Arc::new(move |mut s, _| {
        let web = web.clone();
        tokio::spawn(async move { if let Ok(mut t) = tokio::net::TcpStream::connect(&web).await { let _ = tokio::io::copy_bidirectional(&mut s, &mut t).await; } });
    });
    let h = Host::start(dir.into(), game, handler, Arc::new(|_: &str| "{}".to_string()), Arc::new(|l| println!("{l}"))).await?;
    println!("{}", if h.online(Duration::from_secs(15)).await { "online" } else { "no relay yet (is there internet?)" });
    println!("{}", h.code());
    loop {
        tokio::time::sleep(Duration::from_secs(10)).await;
        for p in h.peers() { println!("  {} {} ms {} up {} KB down {} KB", p.name, p.rtt, if p.direct { "direct" } else { "relay" }, p.up / 1024, p.down / 1024); }
    }
}
async fn join(code: String, name: String, key: String, web: String) -> Result<(), String> {
    let l = Link::start(&code, &name, key.into(), web.parse().unwrap_or(9999)).await?;
    let mut last = String::new();
    loop {
        let s = l.status();
        let t = format!("{:?} {} game 127.0.0.1:{} GodEye http://127.0.0.1:{} {}", s.phase, if s.direct { "direct" } else { "relay" }, s.game_port, s.web_port, s.error);
        if t != last { println!("{t} ({} ms)", s.rtt); last = t; }
        if s.phase == Phase::Refused { return Err(s.error); }
        tokio::time::sleep(Duration::from_millis(500)).await;
    }
}
