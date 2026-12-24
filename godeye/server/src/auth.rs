//! GodEye accounts. users.json next to godeye.json holds name, role and an scrypt hash per user. Sessions live in memory:
//! an HttpOnly, SameSite=Strict cookie plus a CSRF token that every POST must echo in X-CSRF-Token.
use crate::util::*;
use serde::{Deserialize, Serialize};
use serde_json::{json, Value};
use std::{collections::HashMap, path::PathBuf};

#[derive(Clone, Copy, PartialEq, Eq, Debug, Serialize, Deserialize)]
pub enum Role { HACKER, DISPATCH, OPERATOR, ADMIN }
impl Role {
    pub fn parse(s: &str) -> Option<Role> { Some(match s { "HACKER" => Role::HACKER, "DISPATCH" => Role::DISPATCH, "OPERATOR" => Role::OPERATOR, "ADMIN" => Role::ADMIN, _ => return None }) }
    pub fn name(self) -> &'static str { match self { Role::HACKER => "HACKER", Role::DISPATCH => "DISPATCH", Role::OPERATOR => "OPERATOR", Role::ADMIN => "ADMIN" } }
}

#[derive(Clone, Serialize, Deserialize)]
pub struct User {
    pub name: String,
    pub role: Role,
    pub salt: String,
    pub hash: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub created: Option<String>,
    #[serde(rename = "lastLogin", skip_serializing_if = "Option::is_none")]
    pub last_login: Option<String>,
}

pub fn name_ok(n: &str) -> bool { (2..=24).contains(&n.len()) && n.bytes().all(|c| c.is_ascii_alphanumeric() || b"_.-".contains(&c)) }
pub fn password_ok(p: &str) -> bool { (8..=200).contains(&p.chars().count()) }
pub fn check_new(name: &str, password: &str) -> Result<(), String> {
    if !name_ok(name) { return Err("names are 2-24 letters, digits, _ . -".into()); }
    if !password_ok(password) { return Err("passwords are 8-200 characters".into()); }
    Ok(())
}
/// slow on purpose (about 40 ms): never while the state is locked
pub fn hash_password(password: &str, salt: &str) -> String {
    let mut out = [0u8; 32];
    let p = scrypt::Params::new(14, 8, 1, 32).expect("scrypt parameters");
    scrypt::scrypt(password.as_bytes(), salt.as_bytes(), &p, &mut out).expect("scrypt");
    out.iter().map(|b| format!("{b:02x}")).collect()
}
pub fn new_hash(password: &str) -> (String, String) { let salt = random_hex(16); let h = hash_password(password, &salt); (salt, h) }

pub struct Users { file: PathBuf, list: Vec<User> }
impl Users {
    pub fn load(file: PathBuf) -> Users {
        let list = std::fs::read_to_string(&file).ok().and_then(|t| serde_json::from_str::<Vec<Value>>(&t).ok()).unwrap_or_default()
            .into_iter().filter_map(|v| serde_json::from_value(v).ok()).collect();
        Users { file, list }
    }
    pub fn count(&self) -> usize { self.list.len() }
    pub fn save(&self) -> std::io::Result<()> { write_whole(&self.file, &(serde_json::to_string_pretty(&self.list).unwrap_or_default() + "\n")) }
    pub fn get(&self, name: &str) -> Option<&User> { self.list.iter().find(|u| u.name.eq_ignore_ascii_case(name)) }
    fn get_mut(&mut self, name: &str) -> Option<&mut User> { self.list.iter_mut().find(|u| u.name.eq_ignore_ascii_case(name)) }
    /// a new account, its password already hashed
    pub fn create(&mut self, name: &str, role: Role, (salt, hash): (String, String)) -> Result<(), String> {
        if self.get(name).is_some() { return Err("that name is taken".into()); }
        self.list.push(User { name: name.into(), role, salt, hash, created: Some(iso_now()), last_login: None });
        self.save().map_err(|e| format!("could not save the account: {e}"))
    }
    pub fn set_role(&mut self, name: &str, role: Role) { if let Some(u) = self.get_mut(name) { u.role = role; } let _ = self.save(); }
    pub fn set_password(&mut self, name: &str, (salt, hash): (String, String)) { if let Some(u) = self.get_mut(name) { u.salt = salt; u.hash = hash; } let _ = self.save(); }
    pub fn touch_login(&mut self, name: &str) { if let Some(u) = self.get_mut(name) { u.last_login = Some(iso_now()); } let _ = self.save(); }
    pub fn admins(&self) -> usize { self.list.iter().filter(|u| u.role == Role::ADMIN).count() }
    pub fn remove(&mut self, name: &str) -> bool { let n = self.list.len(); self.list.retain(|u| !u.name.eq_ignore_ascii_case(name)); let _ = self.save(); n != self.list.len() }
    pub fn role_of(&self, name: &str) -> Option<Role> { self.get(name).map(|u| u.role) }
    pub fn public_list(&self) -> Value {
        Value::Array(self.list.iter().map(|u| {
            let mut o = json!({"name": u.name, "role": u.role});
            if let Some(c) = &u.created { o["created"] = json!(c); }
            if let Some(l) = &u.last_login { o["lastLogin"] = json!(l); }
            o
        }).collect())
    }
}

#[derive(Clone)]
pub struct Session { pub id: String, pub user: String, pub role: Role, pub csrf: String, pub expires: i64 }
const SESSION_MS: i64 = 12 * 3600 * 1000;
#[derive(Default)]
pub struct Sessions { by_id: HashMap<String, Session> }
impl Sessions {
    pub fn create(&mut self, u: &User) -> Session {
        let now = now_ms();
        self.by_id.retain(|_, s| s.expires > now);
        let s = Session { id: random_hex(32), user: u.name.clone(), role: u.role, csrf: random_hex(24), expires: now + SESSION_MS };
        self.by_id.insert(s.id.clone(), s.clone());
        s
    }
    pub fn get(&self, cookie: Option<&str>) -> Option<Session> {
        let id = cookie?.split(';').find_map(|c| c.trim().strip_prefix("ge_session="))?;
        self.by_id.get(id).filter(|s| s.expires > now_ms()).cloned()
    }
    pub fn end(&mut self, id: &str) { self.by_id.remove(id); }
    /// the WebSocket's steering: the page names its session by its CSRF token (the socket may predate the login)
    pub fn by_csrf(&self, csrf: &str) -> Option<&Session> { if csrf.len() != 48 { return None; } self.by_id.values().find(|s| s.csrf == csrf && s.expires > now_ms()) }
    /// after a role change or a deletion: open sessions follow (a new role) or end (None)
    pub fn update_user(&mut self, name: &str, role: Option<Role>) {
        match role {
            Some(r) => for s in self.by_id.values_mut() { if s.user.eq_ignore_ascii_case(name) { s.role = r; } },
            None => self.by_id.retain(|_, s| !s.user.eq_ignore_ascii_case(name)),
        }
    }
}
/// `secure`: on the public (https) address the cookie is never sent over plain http
pub fn cookie(s: Option<&Session>, secure: bool) -> String {
    let flags = format!("HttpOnly; SameSite=Strict; Path=/{}", if secure { "; Secure" } else { "" });
    match s { Some(s) => format!("ge_session={}; {flags}; Max-Age={}", s.id, SESSION_MS / 1000), None => format!("ge_session=; {flags}; Max-Age=0") }
}

/// events per address in a time window: failed logins (5 in 5 minutes), new accounts (3 an hour)
pub struct Window { ms: i64, max: usize, at: HashMap<String, Vec<i64>> }
impl Window {
    pub fn new(ms: i64, max: usize) -> Window { Window { ms, max, at: HashMap::new() } }
    pub fn full(&mut self, addr: &str) -> bool {
        let (now, ms) = (now_ms(), self.ms);
        self.at.retain(|_, v| { v.retain(|t| now - t < ms); !v.is_empty() });
        self.at.get(addr).map_or(false, |v| v.len() >= self.max)
    }
    pub fn add(&mut self, addr: &str) { self.at.entry(addr.into()).or_default().push(now_ms()); }
    pub fn clear(&mut self, addr: &str) { self.at.remove(addr); }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn passwords_like_the_old_backend() {   // node:crypto scryptSync("correct horse", "00112233445566778899aabbccddeeff", 32, {N:16384,r:8,p:1})
        assert_eq!(hash_password("correct horse", "00112233445566778899aabbccddeeff"), include_str!("../tests/scrypt.txt").trim());
        assert_ne!(hash_password("wrong", "00112233445566778899aabbccddeeff"), include_str!("../tests/scrypt.txt").trim());
    }
    #[test]
    fn accounts_and_sessions() {
        let f = std::env::temp_dir().join(format!("godeye-users-{}.json", random_hex(6)));
        let mut u = Users::load(f.clone());
        u.create("Ana", Role::DISPATCH, new_hash("correct horse")).unwrap();
        assert!(u.create("ana", Role::HACKER, new_hash("correct horse")).is_err());
        assert!(check_new("a b", "12345678").is_err() && check_new("ana", "short").is_err() && check_new("ana.b-c_1", "12345678").is_ok());
        let again = Users::load(f.clone());
        let a = again.get("ANA").unwrap();
        assert_eq!((a.role, a.hash == hash_password("correct horse", &a.salt)), (Role::DISPATCH, true));
        let mut s = Sessions::default();
        let x = s.create(a);
        assert_eq!(s.get(Some(&format!("a=1; ge_session={}", x.id))).unwrap().user, "Ana");
        assert!(s.get(Some(&format!("ge_session={}", "0".repeat(64)))).is_none() && s.get(None).is_none());
        assert_eq!(s.by_csrf(&x.csrf).unwrap().user, "Ana");
        s.update_user("ana", Some(Role::ADMIN));
        assert_eq!(s.get(Some(&format!("ge_session={}", x.id))).unwrap().role, Role::ADMIN);
        s.end(&x.id);
        assert!(s.get(Some(&format!("ge_session={}", x.id))).is_none());
        let mut w = Window::new(300000, 5);
        for _ in 0..5 { assert!(!w.full("x")); w.add("x"); }
        assert!(w.full("x") && !w.full("y"));
        w.clear("x"); assert!(!w.full("x"));
        let _ = std::fs::remove_file(f);
    }
}
