//! Small helpers: time, random, loose JSON values as the browsers send them.
use serde_json::Value;

pub fn now_ms() -> i64 { std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_millis() as i64).unwrap_or(0) }
pub fn iso_now() -> String { chrono::Utc::now().format("%Y-%m-%dT%H:%M:%S%.3fZ").to_string() }
/// YYYY-MM-DD, local time
pub fn today() -> String { chrono::Local::now().format("%Y-%m-%d").to_string() }

pub fn random_hex(bytes: usize) -> String {
    let mut b = vec![0u8; bytes];
    getrandom::getrandom(&mut b).expect("no system randomness");
    b.iter().map(|x| format!("{x:02x}")).collect()
}
/// uniform in [lo, hi)
pub fn rand_range(lo: i64, hi: i64) -> i64 {
    let span = (hi - lo).max(1) as u64;
    let zone = u64::MAX - u64::MAX % span;
    loop {
        let mut b = [0u8; 8];
        getrandom::getrandom(&mut b).expect("no system randomness");
        let v = u64::from_le_bytes(b);
        if v < zone { return lo + (v % span) as i64; }
    }
}
/// the same comparison time whatever the contents
pub fn same_bytes(a: &[u8], b: &[u8]) -> bool { a.len() == b.len() && a.iter().zip(b).fold(0u8, |d, (x, y)| d | (x ^ y)) == 0 }

/// a field as text: strings as they are, numbers and booleans printed, missing = ""
pub fn text(v: &Value, key: &str) -> String {
    match v.get(key) { Some(Value::String(s)) => s.clone(), Some(Value::Number(n)) => n.to_string(), Some(Value::Bool(b)) => b.to_string(), _ => String::new() }
}
/// a field as a number: numbers, or strings that hold one
pub fn number(v: &Value, key: &str) -> Option<f64> {
    match v.get(key) { Some(Value::Number(n)) => n.as_f64(), Some(Value::String(s)) => s.trim().parse::<f64>().ok().filter(|x| x.is_finite()), _ => None }
}
/// a field as a whole number (ids)
pub fn whole(v: &Value, key: &str) -> Option<i64> { number(v, key).filter(|x| x.fract() == 0.0 && x.abs() < 1e15).map(|x| x as i64) }
pub fn cut(s: &str, chars: usize) -> String { s.chars().take(chars).collect() }

/// a file replaced in one step: a crash never leaves half of it
pub fn write_whole(path: &std::path::Path, text: &str) -> std::io::Result<()> {
    let tmp = path.with_extension("tmp");
    std::fs::write(&tmp, text)?;
    std::fs::rename(&tmp, path)
}

// ---- for the host app
fn parse(iso: &str) -> Option<chrono::DateTime<chrono::Utc>> { chrono::DateTime::parse_from_rfc3339(iso).ok().map(|d| d.with_timezone(&chrono::Utc)) }
/// "21:04:33" here, for an ISO time in UTC
pub fn local_time(iso: &str) -> Option<String> { parse(iso).map(|d| d.with_timezone(&chrono::Local).format("%H:%M:%S").to_string()) }
pub fn seconds_since(iso: &str) -> Option<i64> { parse(iso).map(|d| (chrono::Utc::now() - d).num_seconds()) }
/// for a file's name: "2026-12-23-01-05-59"
pub fn local_stamp() -> String { chrono::Local::now().format("%Y-%m-%d-%H-%M-%S").to_string() }
pub fn local_date(unix: i64) -> String { chrono::DateTime::from_timestamp(unix, 0).map(|d| d.with_timezone(&chrono::Local).format("%d/%m/%Y  %H:%M").to_string()).unwrap_or_default() }
/// the rank an amount of RP gives (GTA Online's table, as the mod counts it)
pub fn rank_of(rp: i64) -> i64 {
    const T: [i64; 100] = [0,0,800,2100,3800,6100,9500,12500,16000,19800,24000,28500,33400,38700,44200,50200,56400,63000,69900,77100,84700,92500,100700,109200,118000,127100,136500,146200,156200,166500,177100,188000,199200,210700,222400,234500,246800,259400,272300,285500,299000,312700,326800,341000,355600,370500,385600,401000,416600,432600,448800,465200,482000,499000,516300,533800,551600,569600,588000,606500,625400,644500,683400,683400,703300,723400,743800,764500,785400,806500,827900,849600,871500,893600,916000,938700,961600,984700,1008100,1031800,1055700,1079800,1104200,1128800,1153700,1178800,1204200,1229800,1255600,1281700,1308100,1334600,1361400,1388500,1415800,1443300,1471100,1499100,1527300,1555800];
    let at = |l: i64| if l <= 1 { 0 } else if l <= 99 { T[l as usize] } else { let n = l - 99; 1555800 + n * 28500 + n * (n + 1) / 2 * 50 };
    let (mut lo, mut hi) = (1, 8000);
    while lo < hi { let m = (lo + hi + 1) / 2; if at(m) <= rp { lo = m } else { hi = m - 1 } }
    lo
}
