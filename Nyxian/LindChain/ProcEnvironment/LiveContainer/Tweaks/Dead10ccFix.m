/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2023 - 2026 LiveContainer
 * Copyright (C) 2026 emexlab
 *
 * This file is part of LiveContainer.
 *
 * LiveContainer is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * LiveContainer is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with Nyxian. If not, see <https://www.gnu.org/licenses/>.
 */

#include <sys/xattr.h>
#include "utils.h"
#include <unistd.h>
#include <LindChain/ProcEnvironment/Surface/libkern/bsd/proc_info.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <fcntl.h>
#include <spawn.h>
#include <dlfcn.h>
#import <objc/runtime.h>
@import Foundation;

//extern int _sqlite3_lockstate(const char *path, int pid);

@interface Dead10ccFix : NSObject
@property(nonatomic) BOOL methodInited;
@property(nonatomic) int deboundeToken;
- (void)handleAppDidEnterBackground:(NSNotification *)notification;
- (void)_handleTaskCompletionAndTerminate:(id)arg1;
@end
@interface UIApplication : NSObject
@property (nonatomic, readonly) NSTimeInterval backgroundTimeRemaining;
+ (instancetype)sharedApplication;
- (int)applicationState;
@end

Dead10ccFix* fix = nil;

void initDead10ccFix(void)
{
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        fix = [[Dead10ccFix alloc] init];
        [NSNotificationCenter.defaultCenter addObserver:fix selector:@selector(handleAppDidEnterBackground:) name:NSExtensionHostDidEnterBackgroundNotification object:nil];
    });
}

@implementation Dead10ccFix

- (void)handleAppDidEnterBackgroundReal {
    NSSet* locks = [self _lock_lockedFilePathsIgnoring:[NSMutableSet set]];
    for(NSString* path in locks) {
        unsigned char value = 0x01;

        setxattr([path UTF8String], "com.apple.runningboard.can-suspend-locked", &value, sizeof(value),0,0);
    }
}

// https://gist.github.com/JJTech0130/07e2458df592faad1d2ba72283a0ca50
- (NSMutableSet *)_lock_lockedFilePathsIgnoring: (NSMutableSet *)ignoring {
    int pid = getpid();
    int pidinfo_size = proc_pidinfo(pid, PROC_PIDLISTFDS, 0, NULL, 0);
    if(pidinfo_size <= 0)
    {
        return nil;
    }

    void *pidinfo = malloc(pidinfo_size);
    if(pidinfo == NULL)
    {
        return nil;
    }
    pidinfo_size = proc_pidinfo(pid, PROC_PIDLISTFDS, 0, pidinfo, pidinfo_size);

    NSMutableSet *openFilePaths = [NSMutableSet set];

    if(pidinfo_size >= 8)
    {
        uint64_t count = pidinfo_size / sizeof(struct proc_fdinfo);
        struct proc_fdinfo *fdinfo = (struct proc_fdinfo *)pidinfo;

        for(uint64_t i = 0; i < count; i++)
        {
            struct proc_fdinfo *entry = &fdinfo[i];
            if(entry->proc_fdtype != PROX_FDTYPE_VNODE)
            {
                continue;
            }

            struct vnode_fdinfowithpath vnodeinfo;
            int vnodeinfo_size = proc_pidfdinfo(pid, entry->proc_fd, PROC_PIDFDVNODEPATHINFO, &vnodeinfo, sizeof(vnodeinfo));
            if(vnodeinfo_size == 0)
            {
                continue;
            }
            else if (vnodeinfo_size < sizeof(vnodeinfo))
            {
                continue;
            }

            int64_t pathlen = strlen(vnodeinfo.pvip.vip_path);
            if(pathlen == 0)
            {
                continue;
            }

            NSString *path = [[NSFileManager defaultManager] stringWithFileSystemRepresentation:vnodeinfo.pvip.vip_path length:pathlen];
            if(path == nil)
            {
                continue;
            }

            path = [path stringByStandardizingPath];
            [openFilePaths addObject:path];
        }
    }

    free(pidinfo);

    NSMutableSet *lockedFilePaths = [NSMutableSet set];

    for (NSString *path in openFilePaths) {
        char *path_c = (char *)[path UTF8String];
        struct stat statbuf;
        if (stat(path_c, &statbuf) != 0) {
            // _rbs_process_log with %{public}@ Could not stat %{public}@: %{public}s
            NSLog(@"Could not stat %@: %s", path, strerror(errno));
            continue;
        }

        if ((statbuf.st_mode & S_IFMT) != S_IFREG) {
            // _rbs_process_log with %{public}@ Not checking lock on special file: %{public}@
//            NSLog(@"Not checking lock on special file: %@", path);
            continue;
        }

        for (NSString *ignoringPath in ignoring) {
            if ([path hasPrefix:ignoringPath]) {
                // _rbs_process_log with %{public}@: Ignoring file %{public}@ because it is in an allowed path:  %{public}@
//                NSLog(@"Ignoring file %@ because it is in an allowed path: %@", path, ignoringPath);
                continue;
            }
        }

        if ([path hasSuffix:@"-shm"] || [path hasSuffix:@"-wal"] || [path hasSuffix:@"-journal"]) {
            // _rbs_process_log with %{public}@ Ignoring SQLite journal file: %{public}@
//            NSLog(@"Ignoring SQLite journal file: %@", path);
            continue;
        }

        if (getxattr(path_c, "com.apple.runningboard.can-suspend-locked", NULL, 0, 0, 0) == 1) {
            char value;
            getxattr(path_c, "com.apple.runningboard.can-suspend-locked", &value, sizeof(value), 0, 0);
            if (value != 0) {
                // _rbs_process_log with %{public}@ Ignoring file with can-suspend-locked: %{public}@
//                NSLog(@"Ignoring file with can-suspend-locked: %@", path);
                continue;
            }
        }
        int (*_sqlite3_lockstate)(char*, int) = dlsym(RTLD_DEFAULT, "_sqlite3_lockstate");
        int sqlite_lock = _sqlite3_lockstate ? _sqlite3_lockstate(path_c, pid) : -1;
        if(sqlite_lock == 0)
        {
            continue;
        }

        if(sqlite_lock == 1)
        {
            [lockedFilePaths addObject:path];
        }
        else
        {
            int fd = open(path_c, O_RDONLY | O_NOCTTY);
            if(fd < 0)
            {
                continue;
            }

            struct flock fl;
            memset(&fl, 0, sizeof(fl));
            fl.l_type = F_WRLCK;
            fl.l_pid = pid;

            int lock = fcntl(fd, F_GETLKPID, &fl);
            close(fd);

            if(lock == -1)
            {
                continue;
            }

            if((fl.l_type &~ F_UNLCK) == 1)
            {
                [lockedFilePaths addObject:path];
            }
        }
    }

    return lockedFilePaths;
}

- (void)handleAppDidEnterBackground:(NSNotification *)notification {
    if(!_methodInited) {
        _methodInited = YES;
        // hack: steal -[UIApplication _handleTaskCompletionAndTerminate:]
        Class class = NSClassFromString(@"UIApplication");
        SEL sel = @selector(_handleTaskCompletionAndTerminate:);
        Method method = class_getInstanceMethod(class, sel);
        class_addMethod(Dead10ccFix.class, sel, method_getImplementation(method), method_getTypeEncoding(method));
    }
    // this will call _UIApplicationCallWhenBackgroundTaskCountReachesZero which calls _terminateWithStatus: when no background tasks are left
    [self _handleTaskCompletionAndTerminate:self];
}

- (void)_terminateWithStatus:(int)status {
    // Fake implementation from UIApplication
    [self handleAppDidEnterBackgroundReal];
    //    NSLog(@"Backtrace: %@", [NSThread performSelector:@selector(ams_symbolicatedCallStackSymbols)]);
    if([[NSClassFromString(@"UIApplication") sharedApplication] applicationState] != 0) {
        self.deboundeToken += 1;
        int curToken = self.deboundeToken;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            if(self.deboundeToken != curToken) {
                return;
            }
            [self _handleTaskCompletionAndTerminate:self];
        });
    }
}

- (BOOL)waitForBackgroundTaskCompletion {
    // Fake implementation from UIApplicationSceneTransitionContext for _handleTaskCompletionAndTerminate:
    return YES;
}

- (void)_handleTaskCompletionAndTerminate:(id)arg1
{
}

@end
