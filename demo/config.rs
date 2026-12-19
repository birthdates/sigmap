// Sample Rust module for sigmap demo
pub struct Config {
    pub workers: usize,
    pub timeout_ms: u64,
}

pub fn load_defaults() -> Config {
    Config {
        workers: 4,
        timeout_ms: 1500,
    }
}

pub fn validate(cfg: &Config) -> bool {
    if cfg.workers == 0 || cfg.timeout_ms == 0 {
        return false;
    }
    true
}
