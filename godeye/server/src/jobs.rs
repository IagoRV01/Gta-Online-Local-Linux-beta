//! Children that end with this process, even when it crashes (a Windows job object; elsewhere kill_on_drop does what it can).
#[cfg(windows)]
mod imp {
    use std::sync::OnceLock;
    use windows::Win32::{Foundation::*, System::{JobObjects::*, Threading::*}};
    struct Job(HANDLE);
    unsafe impl Send for Job {}
    unsafe impl Sync for Job {}
    static JOB: OnceLock<Option<Job>> = OnceLock::new();
    pub fn tie(pid: u32) {
        let job = JOB.get_or_init(|| unsafe {
            let j = CreateJobObjectW(None, None).ok()?;
            let mut l = JOBOBJECT_EXTENDED_LIMIT_INFORMATION::default();
            l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(j, JobObjectExtendedLimitInformation, &l as *const _ as *const _, std::mem::size_of_val(&l) as u32).ok()?;
            Some(Job(j))
        });
        let Some(job) = job else { return };
        unsafe {
            if let Ok(p) = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, false, pid) { let _ = AssignProcessToJobObject(job.0, p); let _ = CloseHandle(p); }
        }
    }
}
#[cfg(not(windows))]
mod imp { pub fn tie(_pid: u32) {} }
pub use imp::tie;
