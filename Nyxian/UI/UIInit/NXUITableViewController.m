/*
 * SPDX-License-Identifier: LicenseRef-EPSL-1.2
 *
 * Copyright (C) 2025 - 2026 emexlab
 *
 * This file is part of Nyxian.
 *
 * Licensed under the emexLabs Public Source License, version 1.2
 * (EPSL 1.2).
 *
 * Private use and modification are permitted under the license.
 * Redistribution of source or binaries, modified or unmodified,
 * requires prior written permission from emexLabs.
 *
 * External deployment is subject to the source-availability
 * requirements and other conditions of the license.
 *
 * Provided "AS IS", without warranty, to the extent permitted by law.
 *
 * See LICENSE for the full license terms.
 */

#import <Nyxian-Swift.h>
#import <UIKit/UIKit.h>
#import <UI/UIInit/NXUITableViewController.h>

@implementation NXUITableViewController

- (void)viewDidLoad
{
    [super viewDidLoad];
    self.view.backgroundColor = LDETheme.currentTheme.appTableView;
    self.tableView.backgroundColor = LDETheme.currentTheme.appTableView;
    self.tableView.separatorColor = LDETheme.currentTheme.gutterHairlineColor;
}

- (void)viewWillAppear:(BOOL)animated
{
    [super viewWillAppear:animated];
    self.view.backgroundColor = LDETheme.currentTheme.appTableView;
}

- (void)viewDidAppear:(BOOL)animated
{
    [super viewDidAppear:animated];
    
    self.view.backgroundColor = LDETheme.currentTheme.appTableView;
    self.tableView.separatorColor = LDETheme.currentTheme.gutterHairlineColor;
    
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(handleRethemeNotification:) name:@"uiColorChangeNotif" object:nil];
}

- (void)viewDidDisappear:(BOOL)animated
{
    [super viewDidDisappear:animated];
    
    [NSNotificationCenter.defaultCenter removeObserver:self];
}

- (void)handleRethemeNotification:(NSNotification*)notification
{
    self.view.backgroundColor = LDETheme.currentTheme.appTableView;
    self.tableView.backgroundColor = LDETheme.currentTheme.appTableView;
    self.tableView.separatorColor = LDETheme.currentTheme.gutterHairlineColor;
    
    for(UITableViewCell *cell in self.tableView.visibleCells)
    {
        cell.backgroundColor = LDETheme.currentTheme.appTableCell;
    }
}

@end
