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

import Foundation
import UIKit
import MobileDevelopmentKit

class DebugItem: Codable {
    let severity: MDKDiagnosticLevel
    let message: String
    let originator: String
    
    // TODO: make CCSourceLocation conforming to codable
    private var isValid: Bool = false
    private var line: CFIndex = 0
    private var column: CFIndex = 0
    var sourceLocation: MDKSourceLocation = .zero
    
    init(originator: String = "self", severity: MDKDiagnosticLevel, message: String, sourceLocation: MDKSourceLocation = .zero) {
        self.originator = originator
        self.severity = severity
        self.message = message
        self.sourceLocation = sourceLocation
    }
}

class DebugObject: Codable {
    enum Flavour: Codable {
        case File
        case Message
    }
    
    let title: String
    let flavour: Flavour
    var debugItems: [DebugItem] = []
    
    init(title: String, flavour: Flavour) {
        self.title = title
        self.flavour = flavour
    }
}

class DebugDatabase: Codable {
    var debugObjects: [String:DebugObject] = [:]
    var lock: os_unfair_lock = os_unfair_lock()
    
    enum CodingKeys: String, CodingKey {
        case debugObjects
    }
    
    static func getDatabase(ofPath path: String) -> DebugDatabase {
        do {
            let data = try Data(contentsOf: URL(fileURLWithPath: path))
            let decoder = JSONDecoder()
            let db = try decoder.decode(DebugDatabase.self, from: data)
            let fileManager = FileManager.default
            let keys = db.debugObjects.keys
            for key in keys {
                guard let object = db.debugObjects[key] else { continue }
                if object.flavour == .File {
                    if !fileManager.fileExists(atPath: key) {
                        db.debugObjects.removeValue(forKey: key)
                    }
                }
            }
            
            if db.debugObjects["Internal"] == nil {
                db.debugObjects["Internal"] = DebugObject(title: "Internal", flavour: .Message)
            }
            
            return db
            
        } catch {
            print("Failed to decode certblob or missing file:", error)
            let debugDatabase = DebugDatabase()
            debugDatabase.debugObjects["Internal"] = DebugObject(title: "Internal", flavour: .Message)
            return debugDatabase
        }
    }
    
    func saveDatabase(toPath path: String) {
        do {
            let encoder = JSONEncoder()
            encoder.outputFormatting = .prettyPrinted
            if let jsonData = try? encoder.encode(self) {
                try jsonData.write(to: URL(fileURLWithPath: path))
            }
        } catch {
            // TODO: Handle error
        }
    }
    
    func addMessage(message: String, title: String = "Internal", severity: MDKDiagnosticLevel) {
        os_unfair_lock_lock(&self.lock)
        let item = DebugItem(severity: severity, message: message)
        
        guard let internalObject = self.debugObjects[title] else {
            let object = DebugObject(title: title, flavour: .Message)
            object.debugItems.append(item)
            self.debugObjects[title] = object
            os_unfair_lock_unlock(&self.lock)
            return
        }
        
        internalObject.debugItems.append(item)
        
        os_unfair_lock_unlock(&self.lock)
    }
    
    func addDiagnosticMessages(title: String = "Internal", items: [MDKDiagnostic], clearPrevious: Bool = false) {
        os_unfair_lock_lock(&self.lock)
        
        if items.count > 0 {
            var debugItems: [DebugItem] = []
            for item in items {
                debugItems.append(DebugItem(severity: item.level, message: item.message, sourceLocation: item.fileSourceLocation?.location ?? .zero))
            }
            
            guard let internalObject = self.debugObjects[title] else {
                let object = DebugObject(title: title, flavour: .Message)
                object.debugItems.append(contentsOf: debugItems)
                self.debugObjects[title] = object
                os_unfair_lock_unlock(&self.lock)
                return
            }
            
            if clearPrevious {
                internalObject.debugItems.removeAll()
            }
            
            internalObject.debugItems.append(contentsOf: debugItems)
        } else if clearPrevious {
            self.debugObjects.removeValue(forKey: title)
        }
        
        os_unfair_lock_unlock(&self.lock)
    }
    
    private func standardize(_ path: String) -> String {
        return URL(fileURLWithPath: path).standardized.path
    }
    
    func setFileDebug(ofPath path: String, synItems: [MDKDiagnostic]) {
        let absPath = standardize(path)
        
        os_unfair_lock_lock(&lock)
        defer { os_unfair_lock_unlock(&lock) }
        
        if synItems.isEmpty {
            self.debugObjects[absPath] = nil
            return
        }
        
        let fileObject = DebugObject(title: absPath, flavour: .File)
        fileObject.debugItems = synItems.map {
            DebugItem(severity: $0.level, message: $0.message, sourceLocation: $0.fileSourceLocation?.location ?? .zero)
        }
        
        self.debugObjects[absPath] = fileObject
    }

    func appendFileDebug(ofPath path: String, originatorPath: String = "self", synItems: [MDKDiagnostic]) {
        guard !synItems.isEmpty else { return }
        let absPath = standardize(path)
        
        os_unfair_lock_lock(&lock)
        defer { os_unfair_lock_unlock(&lock) }
        
        let fileObject = self.debugObjects[absPath] ?? DebugObject(title: absPath, flavour: .File)
        
        let newItems = synItems.map {
            DebugItem(originator: originatorPath, severity: $0.level, message: $0.message, sourceLocation: $0.fileSourceLocation?.location ?? .zero)
        }
        fileObject.debugItems.append(contentsOf: newItems)
        
        self.debugObjects[absPath] = fileObject
    }

    func removeFileDebug(ofPath path: String) {
        let absPath = standardize(path)
        
        os_unfair_lock_lock(&lock)
        defer { os_unfair_lock_unlock(&lock) }
        self.debugObjects[absPath] = nil
        
        var keysToRemove: [String] = []
        for debugObjectKey in debugObjects.keys {
            debugObjects[debugObjectKey]!.debugItems.removeAll(where: { $0.originator == absPath })
            if debugObjects[debugObjectKey]!.debugItems.isEmpty {
                keysToRemove.append(debugObjectKey)
            }
        }
        
        for key in keysToRemove {
            debugObjects.removeValue(forKey: key)
        }
    }

    func appendDebug(originatorPath: String,
                     synItems: [MDKDiagnostic]) {
        let absOriginatorPath = standardize(originatorPath)
        
        let grouped = Dictionary(grouping: synItems) { item -> String in
            let rawPath = item.fileSourceLocation?.fileURL.path ?? ""
            return rawPath.isEmpty ? "" : standardize(rawPath)
        }
        
        for (absPath, items) in grouped where !absPath.isEmpty {
            appendFileDebug(ofPath: absPath, originatorPath: absOriginatorPath, synItems: items)
        }
    }
    
    func clearDatabase() {
        self.debugObjects = [:]
        self.debugObjects["Internal"] = DebugObject(title: "Internal", flavour: .Message)
    }
    
    func reuseDatabase() {
        self.debugObjects["Internal"] = DebugObject(title: "Internal", flavour: .Message)
    }
}

class UIDebugViewController: UITableViewController {
    let file: String
    var project: NXProject
    var debugDatabase: DebugDatabase
    
    var sortedDebugObjects: [DebugObject] = []
    
    init(project: NXProject) {
        self.project = project
        self.file = project.cacheURL.appendingPathComponent("debug.json").path
        self.debugDatabase = DebugDatabase.getDatabase(ofPath: self.file)
        super.init(style: .insetGrouped)
        self.reloadTableData()
        NotificationCenter.default.addObserver(self, selector: #selector(refreshDebugDatabase), name: Notification.Name("CodeEditorDismissed"), object: nil)
    }
    
    required init?(coder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }
    
    override func viewDidLoad() {
        super.viewDidLoad()
        
        self.title = "Issue Navigator"
        
        tableView.rowHeight = UITableView.automaticDimension
        tableView.estimatedRowHeight = 60
        
        let testButton: UIBarButtonItem = UIBarButtonItem(image: UIImage(systemName: "trash.fill"), style: .plain, target: self, action: #selector(clearDatabase))
        testButton.tintColor = UIColor.systemRed
        self.navigationItem.rightBarButtonItem = testButton
    }
    
    override func tableView(_ tableView: UITableView, numberOfRowsInSection section: Int) -> Int {
        let count = sortedDebugObjects[section].debugItems.count
        return (count > 0) ? count : 1
    }
    
    override func tableView(_ tableView: UITableView, viewForHeaderInSection section: Int) -> UIView? {
        var title: String = sortedDebugObjects[section].title
        if section > 0 {
            title = (sortedDebugObjects[section].title as NSString).lastPathComponent
        }
        
        let headerView = UIView()
        headerView.backgroundColor = .clear

        let label = UILabel()
        label.translatesAutoresizingMaskIntoConstraints = false
        label.text = "\(title) • \(sortedDebugObjects[section].debugItems.count)"
        label.font = UIFont.preferredFont(forTextStyle: .footnote)
        label.textColor = .label
        label.numberOfLines = 1

        headerView.addSubview(label)

        NSLayoutConstraint.activate([
            label.leadingAnchor.constraint(equalTo: headerView.leadingAnchor, constant: 16),
            label.trailingAnchor.constraint(equalTo: headerView.trailingAnchor, constant: -16),
            label.topAnchor.constraint(equalTo: headerView.topAnchor, constant: 8),
            label.bottomAnchor.constraint(equalTo: headerView.bottomAnchor, constant: -4)
        ])

        return headerView
    }

    override func tableView(_ tableView: UITableView, heightForHeaderInSection section: Int) -> CGFloat {
        return UITableView.automaticDimension
    }
    
    override func numberOfSections(in tableView: UITableView) -> Int {
        return sortedDebugObjects.count
    }
    
    override func tableView(_ tableView: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
        let items = sortedDebugObjects[indexPath.section].debugItems
        let item = (items.count > 0) ? items[indexPath.row] : DebugItem(severity: .note, message: "Contains no messages")
        
        let cell = UITableViewCell()
        cell.textLabel?.text = item.message
        cell.textLabel?.numberOfLines = 0;
        cell.textLabel?.font = UIFont.systemFont(ofSize: 14.0, weight: .regular)
        cell.textLabel?.translatesAutoresizingMaskIntoConstraints = false
        
        let tintColor: UIColor = {
            switch item.severity {
            case .warning:
                return UIColor.systemOrange
            case .fatal:
                fallthrough
            case .error:
                return UIColor.systemRed
            default:
                return UIColor.systemBlue
            }
        }()
        
        let symbolName: String = {
            switch item.severity {
            case .warning:
                return "exclamationmark.triangle.fill"
            case .fatal:
                fallthrough
            case .error:
                return "xmark.octagon.fill"
            default:
                return "info.circle.fill"
            }
        }()
        
        cell.contentView.backgroundColor = tintColor.withAlphaComponent(0.6)
        
        // The stripe where we will place the SFSymbol later on
        let stripeView: UIView = UIView()
        stripeView.backgroundColor = tintColor
        stripeView.translatesAutoresizingMaskIntoConstraints = false
        
        // Image View
        let configuration: UIImage.SymbolConfiguration = UIImage.SymbolConfiguration(pointSize: 8.0)
        let image: UIImage? = UIImage(systemName: symbolName, withConfiguration: configuration)
        let imageView: UIImageView = UIImageView(image: image)
        imageView.tintColor = .label
        imageView.translatesAutoresizingMaskIntoConstraints = false
        stripeView.addSubview(imageView)
        
        cell.contentView.addSubview(stripeView)
        
        // Setting the constraints how we wanna layout our views
        NSLayoutConstraint.activate([
            stripeView.topAnchor.constraint(equalTo: cell.contentView.topAnchor),
            stripeView.bottomAnchor.constraint(equalTo: cell.contentView.bottomAnchor),
            stripeView.leadingAnchor.constraint(equalTo: cell.contentView.leadingAnchor),
            stripeView.widthAnchor.constraint(equalToConstant: 20),
            
            cell.textLabel!.centerYAnchor.constraint(equalTo: cell.contentView.centerYAnchor),
            cell.textLabel!.leadingAnchor.constraint(equalTo: stripeView.trailingAnchor, constant: 10),
            cell.textLabel!.trailingAnchor.constraint(equalTo: cell.contentView.trailingAnchor, constant: -10),
            
            cell.contentView.heightAnchor.constraint(equalTo: cell.textLabel!.heightAnchor, constant: 20),
            
            imageView.centerYAnchor.constraint(equalTo: stripeView.centerYAnchor),
            imageView.centerXAnchor.constraint(equalTo: stripeView.centerXAnchor)
        ])
        
        cell.separatorInset = .zero
        cell.layoutMargins = .zero
        cell.preservesSuperviewLayoutMargins = false
        
        return cell
    }
    
    override func tableView(_ tableView: UITableView, didSelectRowAt indexPath: IndexPath) {
        self.tableView.deselectRow(at: indexPath, animated: true)
        
        let object: DebugObject = sortedDebugObjects[indexPath.section]
        if object.flavour != .File {
            // It's not a file
            return
        }
        
        let item: DebugItem = object.debugItems[indexPath.row]
        if !item.sourceLocation.isValid.boolValue {
            // It's not a file location
            return
        }
        
        let fileURL = URL(fileURLWithPath: object.title)
        
        if UIDevice.current.userInterfaceIdiom == .pad {
            NotificationCenter.default.post(name: Notification.Name("FileListAct"), object: ["open",fileURL.path,"\(item.sourceLocation.line)","\(item.sourceLocation.column)"])
            self.dismiss(animated: true)
        } else {
            guard let codeEditor = CodeEditorViewController(
                project: project,
                url: fileURL,
                line: item.sourceLocation.line,
                column: item.sourceLocation.column
            ) else {
                return
            }
            
            let fileVC = UINavigationController(rootViewController: codeEditor)
            fileVC.modalPresentationStyle = .overFullScreen
            self.present(fileVC, animated: true)
        }
    }
    
    @objc func reloadTableData() {
        os_unfair_lock_lock(&debugDatabase.lock)
        self.sortedDebugObjects = debugDatabase.debugObjects.values.sorted {
            if $0.title == "Internal" && $1.title != "Internal" {
                return true
            }
            if $1.title == "Internal" && $0.title != "Internal" {
                return false
            }
            if $0.flavour == .Message && $1.flavour != .Message {
                return true
            }
            if $1.flavour == .Message && $0.flavour != .Message {
                return false
            }
            return $0.title > $1.title
        }
        os_unfair_lock_unlock(&debugDatabase.lock)
        tableView.reloadData()
    }
    
    @objc func clearDatabase() {
        debugDatabase.clearDatabase()
        debugDatabase.saveDatabase(toPath: self.file)
        self.reloadTableData()
    }
    
    @objc func refreshDebugDatabase() {
        self.debugDatabase = DebugDatabase.getDatabase(ofPath: self.file)
        self.reloadTableData()
    }
}
