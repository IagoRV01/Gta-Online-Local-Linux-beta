//! The invite code: "GTAO-" and base32 (Crockford's alphabet, no I L O U) of the host's public key, a 10-byte secret and a
//! checksum, in groups of five. Case, spaces, dashes and line breaks don't matter, nor text around it in a chat message.
use iroh::EndpointId;

const ABC: &[u8; 32] = b"0123456789ABCDEFGHJKMNPQRSTVWXYZ";
const RAW: usize = 32 + 10 + 3;   // 45 bytes = 72 letters

#[derive(Clone, PartialEq, Eq, Debug)]
pub struct Invite { pub host: EndpointId, pub secret: [u8; 10] }

fn check(b: &[u8]) -> [u8; 3] {   // FNV-1a: catches a mistyped or cut code before any connection
    let h = b.iter().fold(0xcbf29ce484222325u64, |h, c| (h ^ *c as u64).wrapping_mul(0x100000001b3));
    [(h >> 40) as u8, (h >> 24) as u8, (h >> 8) as u8]
}

impl Invite {
    /// the server's short name: the first letters of its key, the same after the code is renewed (the game's cache-<id>)
    pub fn id(&self) -> String { self.to_string().chars().skip(4).filter(|c| *c != '-').take(10).collect() }
}

impl std::fmt::Display for Invite {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        let mut b = Vec::with_capacity(RAW);
        b.extend_from_slice(self.host.as_bytes());
        b.extend_from_slice(&self.secret);
        b.extend_from_slice(&check(&b.clone()));
        f.write_str("GTAO")?;
        let (mut acc, mut bits, mut n) = (0u32, 0, 0);
        for x in b {
            acc = acc << 8 | x as u32; bits += 8;
            while bits >= 5 {
                bits -= 5;
                if n % 6 == 0 { f.write_str("-")?; }
                n += 1;
                write!(f, "{}", ABC[(acc >> bits & 31) as usize] as char)?;
            }
            acc &= (1 << bits) - 1;
        }
        Ok(())
    }
}

impl std::str::FromStr for Invite {
    type Err = String;
    fn from_str(s: &str) -> Result<Self, String> {
        let up = s.to_ascii_uppercase();
        let at = up.find("GTAO").ok_or("That is not an invite code (it starts with GTAO-).")?;
        let (mut acc, mut bits, mut b) = (0u32, 0, Vec::with_capacity(RAW));
        for c in up[at + 4..].bytes() {
            let c = match c { b'O' => b'0', b'I' | b'L' => b'1', c => c };
            let Some(v) = ABC.iter().position(|x| *x == c) else {
                if c.is_ascii_whitespace() || matches!(c, b'-' | b'_' | b'*' | b'`') { continue; } else { break; }
            };
            acc = acc << 5 | v as u32; bits += 5;
            if bits >= 8 { bits -= 8; b.push((acc >> bits) as u8); acc &= (1 << bits) - 1; }
            if b.len() == RAW { break; }
        }
        if b.len() < RAW { return Err("The invite code is cut short: copy all of it.".into()); }
        if check(&b[..42]) != b[42..] { return Err("The invite code has a mistake: copy it again.".into()); }
        let host = EndpointId::from_bytes(b[..32].try_into().expect("32")).map_err(|_| "The invite code is not valid.")?;
        Ok(Invite { host, secret: b[32..42].try_into().expect("10") })
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn round_trip_and_chat_noise() {
        for _ in 0..50 {
            let i = Invite { host: iroh::SecretKey::from_bytes(&crate::random()).public(), secret: crate::random() };
            let t = i.to_string();
            assert_eq!(t.len(), 4 + 72 + 12);
            assert_eq!(t.parse::<Invite>().unwrap(), i);
            assert_eq!(format!("vente: *{}* !!", t.to_lowercase().replace('-', " ")).parse::<Invite>().unwrap(), i);
            assert_eq!(t.replace('0', "o").replace("GTAo", "GTAO").replace('1', "l").parse::<Invite>().unwrap(), i);
            assert!(t[..t.len() - 1].parse::<Invite>().unwrap_err().contains("cut short"));
            let last = if t.ends_with('A') { "B" } else { "A" };
            assert!(format!("{}{last}", &t[..t.len() - 1]).parse::<Invite>().is_err());
        }
        assert!("hola".parse::<Invite>().is_err() && "".parse::<Invite>().is_err());
    }
}
