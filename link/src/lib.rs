//! GTA Local Online over the internet, without opening ports. The host's side and a friend's side meet through iroh
//! (QUIC, end-to-end encrypted): both go out to a public relay, punch a direct path through their routers when they can,
//! and stay on the relay when they can't. What travels:
//!   QUIC datagrams  the game's own UDP packets (ENet), exactly as on the LAN
//!   QUIC streams    one per TCP connection to GodEye
//! Only who has the invite code gets in: the code is the host's public key and a secret, and renewing it shuts the old one.
pub mod code;
pub mod ffi;
pub mod host;
pub mod join;

use std::time::Duration;

pub const ALPN: &[u8] = b"gta-local-online/link/1";
/// a look at a server without coming in: its name, who plays, its version (one JSON answer, then the link closes)
pub const ALPN_INFO: &[u8] = b"gta-local-online/info/1";
pub(crate) const MAX_INFO: usize = 64 * 1024;
/// the largest game packet that fits a datagram on any path: ENet is told to use no more (enet_host.mtu)
pub const GAME_MTU: usize = 1100;
pub(crate) const HELLO: &[u8; 6] = b"GLINK1";
/// why the host closed the link
pub const CLOSE_BAD_CODE: u32 = 1;
pub const CLOSE_BANNED: u32 = 2;
pub const CLOSE_KICKED: u32 = 3;
pub const CLOSE_FULL: u32 = 4;
pub const CLOSE_BYE: u32 = 5;

pub(crate) fn transport(streams: u32) -> iroh::endpoint::QuicTransportConfig {
    use iroh::endpoint::{QuicTransportConfig, VarInt};
    QuicTransportConfig::builder()
        .max_concurrent_bidi_streams(VarInt::from_u32(streams))
        .max_concurrent_uni_streams(VarInt::from_u32(0))
        .max_idle_timeout(Some(Duration::from_secs(20).try_into().expect("idle timeout")))
        .keep_alive_interval(Duration::from_secs(4))
        .datagram_receive_buffer_size(Some(512 * 1024))
        .datagram_send_buffer_size(256 * 1024)   // a burst is dropped oldest first, never queued for seconds
        .build()
}

/// GTA_LINK_RELAY=1 (tests): no direct path at all, as behind the strictest routers; GTA_LINK_LOOP=1: only inside this PC
pub(crate) fn endpoint(key: iroh::SecretKey, streams: u32) -> iroh::endpoint::Builder {
    let b = iroh::Endpoint::builder(iroh::endpoint::presets::N0).secret_key(key).transport_config(transport(streams));
    if std::env::var_os("GTA_LINK_RELAY").is_some() { b.clear_ip_transports() } else if std::env::var_os("GTA_LINK_LOOP").is_some() { b.clear_ip_transports().bind_addr("127.0.0.1:0").expect("a loopback address") } else { b }
}

/// how a link travels now: (rtt in ms, straight to the other PC or through a relay)
pub(crate) fn path_of(c: &iroh::endpoint::Connection) -> (u32, bool) {
    let paths = c.paths();
    let p = paths.iter().find(|p| p.is_selected()).or_else(|| paths.iter().next());
    p.map_or((0, false), |p| (p.rtt().as_millis() as u32, p.is_ip()))
}

/// 32 random bytes from the system
pub(crate) fn random<const N: usize>() -> [u8; N] {
    let mut b = [0u8; N];
    getrandom::fill(&mut b).expect("the system's random numbers");
    b
}

/// this PC's own key, made on the first run and kept in `file`
pub(crate) fn key_file(file: &std::path::Path) -> std::io::Result<iroh::SecretKey> {
    if let Ok(b) = std::fs::read(file) { if let Ok(k) = <[u8; 32]>::try_from(b.as_slice()) { return Ok(iroh::SecretKey::from_bytes(&k)); } }
    let k = random::<32>();
    if let Some(d) = file.parent() { std::fs::create_dir_all(d)?; }
    std::fs::write(file, k)?;
    Ok(iroh::SecretKey::from_bytes(&k))
}
