//! Which zone a point is in, from the zone boxes in map.json (popzone.ipl). The game nests small boxes inside big ones:
//! the smallest box that holds the point wins, then the smallest box by ground area ignoring height.
use crate::names::zone_name;
use serde_json::{json, Value};

struct Bx { lo: [f64; 3], hi: [f64; 3], code: String, area: f64 }
#[derive(Default)]
pub struct Zones { boxes: Vec<Bx> }

impl Zones {
    pub fn load(list: &Value) -> Zones {
        let mut boxes: Vec<Bx> = list.as_array().map(|a| a.iter().filter_map(|b| {
            let b = b.as_array().filter(|b| b.len() == 7)?;
            let n = |i: usize| b[i].as_f64();
            let code = b[6].as_str()?.to_string();
            if matches!(code.as_str(), "OCEANA" | "ISHEISTZONE" | "PROL") { return None; }
            let (lo, hi) = ([n(0)?, n(1)?, n(2)?], [n(3)?, n(4)?, n(5)?]);
            Some(Bx { lo, hi, code, area: (hi[0] - lo[0]) * (hi[1] - lo[1]) })
        }).collect()).unwrap_or_default();
        boxes.shrink_to_fit();
        Zones { boxes }
    }
    pub fn count(&self) -> usize { self.boxes.len() }
    pub fn code_at(&self, x: f64, y: f64, z: f64) -> &str {
        let (mut best, mut vol, mut best2, mut area) = ("", f64::INFINITY, "", f64::INFINITY);
        for b in &self.boxes {
            if x < b.lo[0] || x > b.hi[0] || y < b.lo[1] || y > b.hi[1] { continue; }
            if b.area < area { area = b.area; best2 = &b.code; }
            if z < b.lo[2] - 5.0 || z > b.hi[2] + 5.0 { continue; }
            let v = b.area * (b.hi[2] - b.lo[2]);
            if v < vol { vol = v; best = &b.code; }
        }
        if !best.is_empty() { best } else if !best2.is_empty() { best2 } else if self.boxes.is_empty() { "" } else { "OCEANA" }
    }
    pub fn name_at(&self, x: f64, y: f64, z: f64) -> (String, String) {
        let code = self.code_at(x, y, z);
        (code.to_string(), zone_name(code).unwrap_or(code).to_string())
    }
    /// one label per zone code: the area-weighted centre of its boxes (tiny "fix" boxes ignored)
    pub fn labels(&self) -> Value {
        let mut acc: Vec<(&str, f64, f64, f64)> = Vec::new();
        for b in self.boxes.iter().filter(|b| b.area >= 20000.0) {
            let (cx, cy) = ((b.lo[0] + b.hi[0]) / 2.0, (b.lo[1] + b.hi[1]) / 2.0);
            let i = acc.iter().position(|e| e.0 == b.code).unwrap_or_else(|| { acc.push((&b.code, 0.0, 0.0, 0.0)); acc.len() - 1 });
            acc[i].1 += cx * b.area; acc[i].2 += cy * b.area; acc[i].3 += b.area;
        }
        Value::Array(acc.iter().map(|(c, x, y, a)| json!({"code": c, "name": zone_name(c).unwrap_or(c), "x": (x / a).round() as i64, "y": (y / a).round() as i64, "area": a.round() as i64})).collect())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn smallest_box_wins() {
        let z = Zones::load(&json!([[0, 0, 0, 1000, 1000, 100, "DOWNT"], [100, 100, 0, 200, 200, 50, "LEGSQU"], [0, 0, 0, 9999, 9999, 9999, "OCEANA"]]));
        assert_eq!(z.count(), 2);
        assert_eq!(z.name_at(150.0, 150.0, 10.0).1, "Legion Square");
        assert_eq!(z.code_at(150.0, 150.0, 90.0), "DOWNT");
        assert_eq!(z.code_at(150.0, 150.0, 900.0), "LEGSQU");
        assert_eq!(z.code_at(-5000.0, 0.0, 0.0), "OCEANA");
        assert_eq!(z.labels()[0]["x"], 500);
    }
}
