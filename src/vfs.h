// Hook on the game's virtual file system: GUI files are replaced by evaluated layout templates.
#pragma once

int curWidth();                                       // width of the current GUI mode, 0 = not known yet
void installVfsHook();                                // no-op until the VFS object exists, and when already installed
void startVfsPoller();                                // installs the hook as soon as the VFS object appears
