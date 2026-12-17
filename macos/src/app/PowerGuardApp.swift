import SwiftUI
import AppKit
import Foundation
import Darwin

private struct PowerGuardShieldShape: Shape {
 func path(in rect: CGRect) -> Path {
  var path = Path()
  let point: (CGFloat, CGFloat) -> CGPoint = { x, y in
   CGPoint(x: rect.minX + rect.width * x / 64,
           y: rect.minY + rect.height * y / 72)
  }
  path.move(to: point(32, 2))
  path.addLine(to: point(59, 12))
  path.addLine(to: point(59, 34))
  path.addCurve(to: point(32, 70), control1: point(59, 51), control2: point(49, 63))
  path.addCurve(to: point(5, 34), control1: point(15, 63), control2: point(5, 51))
  path.addLine(to: point(5, 12))
  path.closeSubpath()
  return path
 }
}

private struct PowerGuardMenuBarIcon: View {
 @ObservedObject var model: PowerGuardModel
 var body: some View {
  Image(nsImage: model.menuBarImage)
   .renderingMode(.original)
   .resizable()
   .frame(width: 18, height: 20)
   .accessibilityLabel("Power Guard")
 }
}

private struct ShutdownCountdownPanel: View {
 let remainingSeconds: Int
 private var timeText: String {
  String(format: "%02d:%02d", remainingSeconds / 60, remainingSeconds % 60)
 }
 var body: some View {
  VStack(spacing: 13) {
   Text("External power disconnected")
    .font(.system(size: 17, weight: .semibold))
   Text(timeText)
    .font(.system(size: 68, weight: .bold, design: .rounded))
    .monospacedDigit()
    .foregroundStyle(Color(red: 0.84, green: 0.25, blue: 0.25))
   Text("Power Guard will shut down this Mac when the grace period ends.\nReconnect the monitored power source to cancel.")
    .font(.system(size: 13))
    .multilineTextAlignment(.center)
    .foregroundStyle(.secondary)
  }
  .padding(28)
  .frame(width: 440, height: 230)
 }
}

@MainActor private final class ShutdownCountdownWindow: NSObject, NSWindowDelegate {
 private var window: NSWindow?
 private var hostingView: NSHostingView<ShutdownCountdownPanel>?
 private var countdownActive = false
 private var dismissed = false

 func update(remainingSeconds: Int, enabled: Bool) {
  guard remainingSeconds > 0 else {
   countdownActive = false
   dismissed = false
   window?.orderOut(nil)
   return
  }
  if !countdownActive {
   countdownActive = true
   dismissed = false
  }
  guard enabled, !dismissed else {
   window?.orderOut(nil)
   return
  }
  if window == nil {
   let panel = NSWindow(
    contentRect: NSRect(x: 0, y: 0, width: 440, height: 230),
    styleMask: [.titled, .closable, .miniaturizable],
    backing: .buffered,
    defer: false
   )
   panel.title = "Power Guard — shutdown countdown"
   panel.level = .floating
   panel.collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary]
   panel.isReleasedWhenClosed = false
   panel.delegate = self
   window = panel
  }
  if hostingView == nil {
   hostingView = NSHostingView(rootView: ShutdownCountdownPanel(remainingSeconds: remainingSeconds))
   window?.contentView = hostingView
  } else {
   hostingView?.rootView = ShutdownCountdownPanel(remainingSeconds: remainingSeconds)
  }
  if window?.isVisible != true {
   window?.center()
   window?.makeKeyAndOrderFront(nil)
   NSApp.activate(ignoringOtherApps: true)
  }
 }

 func windowShouldClose(_ sender: NSWindow) -> Bool {
  dismissed = true
  sender.orderOut(nil)
  return false
 }
}

private let controlTool = "/Library/Application Support/Power Guard/power_guardctl"

@MainActor final class PowerGuardModel: ObservableObject {
 @Published var connected=false
 @Published var powerEnabled=false
 @Published var lidEnabled=false
 @Published var powerArmed=false
 @Published var lidArmed=false
 @Published var graceSeconds=15
 @Published var graceRemainingSeconds=0
 @Published var usbPortSelection=0
 @Published var usbPortCount = -1
 @Published var usbPortNames:[String]=[]
 @Published var powerSource="Unknown"
 @Published var errorMessage:String?
 @Published var settingsErrorMessage:String?
 @Published var loginStatusMessage:String?
 @Published var showCountdownWindow: Bool = UserDefaults.standard.bool(forKey: "showCountdownWindow") {
  didSet {
   UserDefaults.standard.set(showCountdownWindow, forKey: "showCountdownWindow")
   updateCountdownWindow()
  }
 }
 @Published var launchAtLogin: Bool = UserDefaults.standard.object(forKey: "launchAtLogin") as? Bool ?? true {
  didSet {
   UserDefaults.standard.set(launchAtLogin, forKey: "launchAtLogin")
   updateLaunchAtLogin()
  }
 }
 private let countdownWindow = ShutdownCountdownWindow()
 private var statusTimer: Timer?
 var menuSymbol:String { connected && (powerArmed || lidArmed) ? "checkmark.shield.fill" : "shield.slash" }
 var menuBarImage: NSImage {
  let color: NSColor
  if !connected {
   color = NSColor(calibratedRed: 0.57, green: 0.62, blue: 0.68, alpha: 1)
  } else if powerEnabled && lidEnabled {
   color = NSColor(calibratedRed: 0.22, green: 0.78, blue: 0.48, alpha: 1)
  } else if powerEnabled || lidEnabled {
   color = NSColor(calibratedRed: 0.96, green: 0.72, blue: 0.18, alpha: 1)
  } else {
   color = NSColor(calibratedRed: 0.88, green: 0.25, blue: 0.25, alpha: 1)
  }
  let image = NSImage(size: NSSize(width: 18, height: 20), flipped: false) { _ in
   let shield = NSBezierPath()
   shield.move(to: NSPoint(x: 9, y: 19))
   shield.line(to: NSPoint(x: 16.5, y: 16.2))
   shield.line(to: NSPoint(x: 16.5, y: 9.2))
   shield.curve(to: NSPoint(x: 9, y: 1), controlPoint1: NSPoint(x: 16.5, y: 4.5), controlPoint2: NSPoint(x: 13.5, y: 1.8))
   shield.curve(to: NSPoint(x: 1.5, y: 9.2), controlPoint1: NSPoint(x: 4.5, y: 1.8), controlPoint2: NSPoint(x: 1.5, y: 4.5))
   shield.line(to: NSPoint(x: 1.5, y: 16.2))
   shield.close()
   color.setFill()
   shield.fill()
   let paragraph = NSMutableParagraphStyle()
   paragraph.alignment = .center
   ("P" as NSString).draw(in: NSRect(x: 3, y: 4.1, width: 12, height: 12),
    withAttributes: [.font: NSFont.systemFont(ofSize: 11.5, weight: .black),
                     .foregroundColor: NSColor(calibratedWhite: 0.04, alpha: 1),
                     .paragraphStyle: paragraph])
   return true
  }
  image.isTemplate = false
  return image
 }
 func ensureLaunchAtLogin() { updateLaunchAtLogin() }
 func startPolling() {
  guard statusTimer == nil else { return }
  DispatchQueue.main.asyncAfter(deadline: .now() + 1.0) { [weak self] in
   self?.updateLaunchAtLogin()
  }
  refresh()
  let timer = Timer(timeInterval: 1, repeats: true) { [weak self] _ in
   Task { @MainActor in self?.refresh() }
  }
  RunLoop.main.add(timer, forMode: .common)
  statusTimer = timer
 }
 private func updateCountdownWindow() {
  countdownWindow.update(
   remainingSeconds: connected ? graceRemainingSeconds : 0,
   enabled: showCountdownWindow
  )
 }
 private func updateLaunchAtLogin() {
  let label = "cloud.eth0.powerguard.gui"
  let domain = "gui/\(getuid())"
  let agentURL = FileManager.default.homeDirectoryForCurrentUser
   .appendingPathComponent("Library/LaunchAgents/\(label).plist")
  do {
   if launchAtLogin {
    let bundledAgentURL = Bundle.main.bundleURL
     .appendingPathComponent("Contents/Library/LaunchAgents/\(label).plist")
    let data = try Data(contentsOf: bundledAgentURL)
    try FileManager.default.createDirectory(
     at: agentURL.deletingLastPathComponent(),
     withIntermediateDirectories: true
    )
    try data.write(to: agentURL, options: .atomic)

    // This is a conventional per-user LaunchAgent. Unlike SMAppService it
    // does not require the unsigned alpha app to pass Apple's code-signing
    // validation. "open -a" reuses the current app instance when enabled
    // from the menu, rather than starting a second copy.
    _ = try runLaunchctl(["bootout", "\(domain)/\(label)"], allowFailure: true)
    _ = try runLaunchctl(["bootstrap", domain, agentURL.path])
    loginStatusMessage = nil
   } else {
    _ = try runLaunchctl(["bootout", "\(domain)/\(label)"], allowFailure: true)
    if FileManager.default.fileExists(atPath: agentURL.path) {
     try FileManager.default.removeItem(at: agentURL)
    }
    loginStatusMessage = nil
   }
  } catch {
   loginStatusMessage = "Could not update the start-at-login setting: \(error.localizedDescription)"
  }
 }

 private func runLaunchctl(_ arguments: [String], allowFailure: Bool = false) throws -> String {
  let process = Process()
  process.executableURL = URL(fileURLWithPath: "/bin/launchctl")
  process.arguments = arguments
  let output = Pipe()
  let errors = Pipe()
  process.standardOutput = output
  process.standardError = errors
  try process.run()
  let stdout = output.fileHandleForReading.readDataToEndOfFile()
  let stderr = errors.fileHandleForReading.readDataToEndOfFile()
  process.waitUntilExit()
  let message = String(data: stderr.isEmpty ? stdout : stderr, encoding: .utf8)?
   .trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
  if process.terminationStatus != 0 && !allowFailure {
   throw NSError(
    domain: "PowerGuardLoginAgent",
    code: Int(process.terminationStatus),
    userInfo: [NSLocalizedDescriptionKey: message.isEmpty ? "launchctl failed." : message]
   )
  }
  return message
 }
 func refresh(completion:(()->Void)?=nil) {
  run(["status"]) { result in
   switch result {
   case .success(let data):
    guard let d=(try? JSONSerialization.jsonObject(with:data)) as? [String:Any],d["ok"] as? Bool == true else {
     self.connected=false;self.errorMessage="Invalid response from protection service.";self.updateCountdownWindow();completion?();return
    }
    self.connected=true;self.powerEnabled=d["power_enabled"] as? Bool ?? false
    self.lidEnabled=d["lid_enabled"] as? Bool ?? false
    self.powerArmed=d["power_armed"] as? Bool ?? false
    self.lidArmed=d["lid_armed"] as? Bool ?? false
    self.graceSeconds=d["grace_seconds"] as? Int ?? 15
    self.graceRemainingSeconds=d["grace_remaining_seconds"] as? Int ?? 0
    self.usbPortSelection=d["usb_port_selection"] as? Int ?? 0
    self.usbPortCount=d["usb_port_count"] as? Int ?? -1
    self.usbPortNames=d["usb_port_names"] as? [String] ?? []
    self.powerSource=d["power_source"] as? String ?? "Unknown";self.errorMessage=nil
   case .failure(let e):
    self.connected=false;self.powerArmed=false;self.lidArmed=false
    self.errorMessage=e.localizedDescription
   }
   self.updateCountdownWindow()
   completion?()
  }
 }
 func apply(power:Bool,lid:Bool,grace:Int,usbPort:Int,completion:((Bool)->Void)?=nil) {
  run(["set",power ? "1":"0",lid ? "1":"0",String(grace),String(usbPort)]) { result in
   switch result {
   case .success:
    self.settingsErrorMessage=nil
    DispatchQueue.main.asyncAfter(deadline:.now()+0.6){self.refresh{completion?(true)}}
   case .failure(let e):
    self.settingsErrorMessage=e.localizedDescription
    completion?(false)
   }
  }
 }
 private func run(_ args:[String],completion:@escaping(Result<Data,Error>)->Void) {
  DispatchQueue.global(qos:.userInitiated).async {
   let p=Process();p.executableURL=URL(fileURLWithPath:controlTool);p.arguments=args
   let out=Pipe(),err=Pipe();p.standardOutput=out;p.standardError=err
   do {
    try p.run();let data=out.fileHandleForReading.readDataToEndOfFile()
    let errorData=err.fileHandleForReading.readDataToEndOfFile();p.waitUntilExit()
    guard p.terminationStatus==0 else {
     let msg=String(data:errorData,encoding:.utf8)?.trimmingCharacters(in:.whitespacesAndNewlines)
     throw NSError(domain:"PowerGuardControl",code:Int(p.terminationStatus),
      userInfo:[NSLocalizedDescriptionKey:msg?.isEmpty == false ? msg!:"Control request failed."])
    }
    DispatchQueue.main.async{completion(.success(data))}
   }catch{DispatchQueue.main.async{completion(.failure(error))}}
  }
 }
}
struct PowerGuardMenu:View {
 @ObservedObject var model:PowerGuardModel
 @Environment(\.openWindow) private var openWindow
 @State private var power=false
 @State private var lid=false
 @State private var grace=15
 @State private var usbPort=0
 @State private var loaded=false
 @State private var applying=false
 var body:some View {
  VStack(alignment:.leading,spacing:13) {
   HStack(spacing:9) {
    Image(systemName:"shield.lefthalf.filled").font(.title2)
    VStack(alignment:.leading,spacing:2) {
     Text("Power Guard").font(.headline)
     Text(model.connected ? "Protection engine connected":"Protection engine unavailable")
      .font(.caption).foregroundColor(model.connected ? Color.secondary : Color.red)
    }
    Spacer();Circle().fill(model.connected ? Color.green:Color.red).frame(width:8,height:8)
   }
   if model.connected {
    Divider()
    HStack{Text("Power source");Spacer();Text(model.powerSource).foregroundStyle(.secondary)}
    protectionStatusRow("Power-source protection", armed: model.powerArmed)
    protectionStatusRow("Lid-close protection", armed: model.lidArmed)
    if model.graceRemainingSeconds > 0 {
     HStack(spacing:8) {
      Image(systemName:"hourglass").foregroundStyle(.orange)
      Text("Shutdown in \(model.graceRemainingSeconds) seconds")
       .font(.headline).foregroundStyle(.orange)
      Spacer()
     }
     .padding(10).frame(maxWidth:.infinity,alignment:.leading)
     .background(Color.orange.opacity(0.10),in:RoundedRectangle(cornerRadius:8))
     .accessibilityLabel("Shutdown countdown: \(model.graceRemainingSeconds) seconds remaining")
    }
    Divider()
    Toggle("AC power removal protection",isOn:$power)
    Toggle("Lid-close protection",isOn:$lid)
    HStack { Text("Power input"); Spacer(); Picker("Power input",selection:$usbPort) {
     Text("Any power source").tag(0)
     ForEach(model.usbPortNames.indices, id: \.self) { index in
      Text(model.usbPortNames[index]).tag(index + 1)
     }
    }.labelsHidden().frame(width:170) }
    .help("Any power source uses macOS-wide AC/battery detection. Individual USB-C and MagSafe 3 connectors are listed when macOS exposes a reliable connector-to-controller mapping.")
    if model.usbPortCount < 1 {
     Text("Individual power-connector detection is unavailable on this Mac; Any power source remains available.")
      .font(.caption).foregroundStyle(.secondary)
    } else if usbPort > model.usbPortCount {
     Text("The previously selected power connector is not present on this Mac. Choose Any power source or an available connector.")
      .font(.caption).foregroundStyle(.orange)
    }
    HStack(spacing:8) {
     Text("Power-removal grace period")
     Spacer()
     TextField("Seconds",value:$grace,format:.number)
      .textFieldStyle(.roundedBorder)
      .multilineTextAlignment(.trailing)
      .frame(width:68)
     Text("seconds").foregroundStyle(.secondary)
     Stepper("",value:$grace,in:0...3600,step:5).labelsHidden()
    }
    .help("Choose 0 for immediate shutdown, or 1 to 3600 seconds for power-source removal. Physical lid closure always requests immediate shutdown.")
    Button {
     applying=true
     model.apply(power:power,lid:lid,grace:grace,usbPort:usbPort){ success in
      applying=false
      if success {
       power=model.powerEnabled;lid=model.lidEnabled;grace=model.graceSeconds;usbPort=model.usbPortSelection
      }
     }
    } label:{if applying{ProgressView().controlSize(.small)}else{Text("Apply settings")}}
     .buttonStyle(.borderedProminent).disabled(applying || !loaded || (usbPort != 0 && (model.usbPortCount < 1 || usbPort > model.usbPortNames.count)))
    if let settingsError = model.settingsErrorMessage {
     Text(settingsError)
      .font(.caption).foregroundStyle(.red)
      .fixedSize(horizontal: false, vertical: true)
      .textSelection(.enabled)
    }
   }else{
    Text(model.errorMessage ?? "The privileged service could not be reached.")
     .font(.caption).foregroundStyle(.secondary).fixedSize(horizontal:false,vertical:true)
   }
   Toggle("Show shutdown countdown window", isOn: $model.showCountdownWindow)
    .help("Show a prominent floating countdown when power is disconnected. Disabled by default; closing or hiding the window never cancels shutdown protection.")
   Toggle("Start Power Guard at login", isOn: $model.launchAtLogin)
    .help("Launch the Power Guard menu-bar app automatically when you sign in. Enabled by default.")
   if let loginMessage = model.loginStatusMessage {
    VStack(alignment: .leading, spacing: 5) {
     Text(loginMessage).font(.caption).foregroundStyle(.orange).fixedSize(horizontal: false, vertical: true)
    }
   }
   if let e=model.errorMessage,model.connected{Text(e).font(.caption).foregroundStyle(.red)}
   Divider()
   HStack {
    Button("View Logs") { openWindow(id: "power-guard-logs") }.buttonStyle(.plain)
    Spacer()
    Button("Refresh"){loadSettings()}.buttonStyle(.plain)
    Button("Quit"){NSApplication.shared.terminate(nil)}.buttonStyle(.plain)
   }
  }.padding(16).frame(width:330)
   .onAppear { model.ensureLaunchAtLogin(); loadSettings() }
 }
 private func protectionStatusRow(_ title: String, armed: Bool) -> some View {
  HStack(spacing: 7) {
   Circle().fill(armed ? Color.green : Color.red).frame(width: 7, height: 7)
   Text(title)
   Spacer()
   Text(armed ? "Armed" : "Not armed")
    .fontWeight(.medium)
    .foregroundStyle(armed ? Color.green : Color.red)
  }
  .font(.system(size: 12))
 }
 private func loadSettings(){
  loaded=false
  model.refresh{power=model.powerEnabled;lid=model.lidEnabled;grace=model.graceSeconds;usbPort=model.usbPortSelection;loaded=model.connected}
 }
}
private struct PowerGuardLogViewer: View {
 @State private var logText = "Loading Power Guard logs…"
 @State private var loading = false
 var body: some View {
  VStack(alignment: .leading, spacing: 10) {
   HStack {
    Text("Power Guard Logs").font(.headline)
    Spacer()
    Button("Refresh", action: refresh).disabled(loading)
    Button("Copy") {
     NSPasteboard.general.clearContents()
     NSPasteboard.general.setString(logText, forType: .string)
    }.disabled(logText.isEmpty)
   }
   if loading { ProgressView().controlSize(.small) }
   ScrollView {
    Text(logText).font(.system(size: 11, design: .monospaced))
     .textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading)
     .padding(8)
   }.background(Color(nsColor: .textBackgroundColor), in: RoundedRectangle(cornerRadius: 6))
  }
  .padding(14)
  .onAppear { refresh() }
 }
 private func refresh() {
  guard !loading else { return }
  loading = true
  DispatchQueue.global(qos: .userInitiated).async {
   let process = Process()
   process.executableURL = URL(fileURLWithPath: controlTool)
   process.arguments = ["logs"]
   let output = Pipe()
   let errors = Pipe()
   process.standardOutput = output
   process.standardError = errors
   do {
    try process.run()
    let data = output.fileHandleForReading.readDataToEndOfFile()
    let errorData = errors.fileHandleForReading.readDataToEndOfFile()
    process.waitUntilExit()
    let result = String(data: data, encoding: .utf8)?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
    let errorText = String(data: errorData, encoding: .utf8)?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
    DispatchQueue.main.async {
     if process.terminationStatus == 0 {
      logText = result.isEmpty ? "No Power Guard log entries found in the last 24 hours." : result
     } else {
      logText = errorText.isEmpty ? "Could not retrieve Power Guard logs (exit code \(process.terminationStatus))." : errorText
     }
     loading = false
    }
   } catch {
    DispatchQueue.main.async { logText = "Could not read Power Guard logs: \(error.localizedDescription)"; loading = false }
   }
  }
 }}

@main struct PowerGuardApp:App{
 @StateObject private var model: PowerGuardModel
 init() {
  let instance = PowerGuardModel()
  _model = StateObject(wrappedValue: instance)
  instance.startPolling()
 }
 var body:some Scene{
  MenuBarExtra { PowerGuardMenu(model: model) } label: { PowerGuardMenuBarIcon(model: model) }
   .menuBarExtraStyle(.window)
  Window("Power Guard Logs", id: "power-guard-logs") {
   PowerGuardLogViewer()
  }
  .defaultSize(width: 820, height: 540)
 }
}
