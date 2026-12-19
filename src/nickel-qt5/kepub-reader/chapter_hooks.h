#pragma once
// Never open a layout-suppression window without its matching completion hook.
// The timeout is recovery for an abandoned load, not a replacement for closing
// the window before normal post-load layout resumes.
inline bool ntf_chapter_lifecycle_ready(bool start, bool finish)
{
    return start && finish;
}
