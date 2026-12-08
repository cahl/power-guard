import SwiftUI
import AppKit
import Foundation

private let controlTool = "/Library/Application Support/Power Guard/power_guardctl"

@MainActor final class PowerGuardModel: ObservableObject {
 @Published var connected=false
 @Published var powerEnabled=false
 @Published var lidEnabled=false
 @Published var graceSeconds=15
 @Published var graceRemainingSeconds=0
 @Published var usbPortSelection=0
 @Published var usbPortCount = -1
 @Published var powerSource="Unknown"
 @Published var errorMessage:String?
 var menuSymbol:String { connected && (powerEnabled || lidEnabled) ? "checkmark.shield.fill" : "shield.slash" }
 func refresh(completion:(()->Void)?=nil) {
  run(["status"]) { result in
   switch result {
   case .success(let data):
    guard let d=(try? JSONSerialization.jsonObject(with:data)) as? [String:Any],d["ok"] as? Bool == true else {
     self.connected=false;self.errorMessage="Invalid response from protection service.";completion?();return
    }
    self.connected=true;self.powerEnabled=d["power_enabled"] as? Bool ?? false
    self.lidEnabled=d["lid_enabled"] as? Bool ?? false;self.graceSeconds=d["grace_seconds"] as? Int ?? 15
    self.graceRemainingSeconds=d["grace_remaining_seconds"] as? Int ?? 0
    self.usbPortSelection=d["usb_port_selection"] as? Int ?? 0
    self.usbPortCount=d["usb_port_count"] as? Int ?? -1
    self.powerSource=d["power_source"] as? String ?? "Unknown";self.errorMessage=nil
   case .failure(let e):self.connected=false;self.errorMessage=e.localizedDescription
   }
   completion?()
  }
 }
 func apply(power:Bool,lid:Bool,grace:Int,usbPort:Int,completion:(()->Void)?=nil) {
  run(["set",power ? "1":"0",lid ? "1":"0",String(grace),String(usbPort)]) { result in
   switch result {
   case .success:DispatchQueue.main.asyncAfter(deadline:.now()+0.6){self.refresh(completion:completion)}
   case .failure(let e):self.errorMessage=e.localizedDescription;completion?()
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
 @State private var power=false
 @State private var lid=false
 @State private var grace=15
 @State private var usbPort=0
 @State private var loaded=false
 @State private var applying=false
 @State private var countdownRefresh:Timer?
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
     Text("Any USB-C port").tag(0)
     if model.usbPortCount > 0 {
      ForEach(1...model.usbPortCount, id: \.self) { port in
       Text("USB-C port \(port)").tag(port)
      }
     }
    }.labelsHidden().frame(width:170) }
    .help("Any USB-C port uses macOS-wide AC/battery detection. Individual ports are listed only when macOS exposes usable controller information.")
    if model.usbPortCount < 1 {
     Text("Individual USB-C port detection is unavailable on this Mac; Any USB-C port remains available.")
      .font(.caption).foregroundStyle(.secondary)
    } else if usbPort > model.usbPortCount {
     Text("The previously selected USB-C controller is not present on this Mac. Choose Any USB-C port or an available port.")
      .font(.caption).foregroundStyle(.orange)
    }
    HStack(spacing:8) {
     Text("Grace period")
     Spacer()
     TextField("Seconds",value:$grace,format:.number)
      .textFieldStyle(.roundedBorder)
      .multilineTextAlignment(.trailing)
      .frame(width:68)
     Text("seconds").foregroundStyle(.secondary)
     Stepper("",value:$grace,in:1...3600,step:5).labelsHidden()
    }
    .help("Choose a grace period from 1 to 3600 seconds. This setting can be changed while protection is off.")
    Button {
     applying=true
     model.apply(power:power,lid:lid,grace:grace,usbPort:usbPort){
      applying=false;power=model.powerEnabled;lid=model.lidEnabled;grace=model.graceSeconds;usbPort=model.usbPortSelection
     }
    } label:{if applying{ProgressView().controlSize(.small)}else{Text("Apply settings")}}
     .buttonStyle(.borderedProminent).disabled(applying || !loaded || (usbPort != 0 && (model.usbPortCount < 1 || usbPort > model.usbPortCount)))
   }else{
    Text(model.errorMessage ?? "The privileged service could not be reached.")
     .font(.caption).foregroundStyle(.secondary).fixedSize(horizontal:false,vertical:true)
   }
   if let e=model.errorMessage,model.connected{Text(e).font(.caption).foregroundStyle(.red)}
   Divider()
   HStack{Button("Refresh"){loadSettings()}.buttonStyle(.plain);Spacer();Button("Quit"){NSApplication.shared.terminate(nil)}.buttonStyle(.plain)}
  }.padding(16).frame(width:330)
   .onAppear {
    loadSettings()
    countdownRefresh?.invalidate()
    countdownRefresh=Timer.scheduledTimer(withTimeInterval:1,repeats:true){_ in
     Task { @MainActor in model.refresh() }
    }
   }
   .onDisappear { countdownRefresh?.invalidate();countdownRefresh=nil }
 }
 private func loadSettings(){
  loaded=false
  model.refresh{power=model.powerEnabled;lid=model.lidEnabled;grace=model.graceSeconds;usbPort=model.usbPortSelection;loaded=model.connected}
 }
}
@main struct PowerGuardApp:App{
 @StateObject private var model=PowerGuardModel()
 var body:some Scene{
  MenuBarExtra { PowerGuardMenu(model: model) } label: { Image(systemName: model.menuSymbol).symbolRenderingMode(.hierarchical) }
   .menuBarExtraStyle(.window)
 }
}
