// The browser's client as an iPhone app. A WKWebView covers the screen and
// plays the game's page, which the web build made, from the app's own web/
// folder (client/ios/build.sh puts it there).
import UIKit
import WebKit

@main
final class AppDelegate: UIResponder, UIApplicationDelegate {
  // The app has one scene, a window with the game in it.
  func application(
    _ application: UIApplication,
    configurationForConnecting session: UISceneSession,
    options: UIScene.ConnectionOptions
  ) -> UISceneConfiguration {
    let configuration = UISceneConfiguration(name: nil, sessionRole: session.role)
    configuration.delegateClass = SceneDelegate.self
    return configuration
  }
}

final class SceneDelegate: UIResponder, UIWindowSceneDelegate {
  var window: UIWindow?

  func scene(
    _ scene: UIScene, willConnectTo session: UISceneSession,
    options connectionOptions: UIScene.ConnectionOptions
  ) {
    guard let scene = scene as? UIWindowScene else { return }
    let window = UIWindow(windowScene: scene)
    window.rootViewController = GameViewController()
    window.makeKeyAndVisible()
    self.window = window
  }
}

final class GameViewController: UIViewController {
  private lazy var webView: WKWebView = {
    let configuration = WKWebViewConfiguration()
    configuration.setURLSchemeHandler(GameFiles(), forURLScheme: GameFiles.scheme)
    // The page's console.log and console.warn, which carry the client's own
    // lines, go to the app's standard output as well, which
    // xcrun simctl launch --console shows.
    configuration.userContentController.addUserScript(
      WKUserScript(
        source: """
          for (const level of ['log', 'warn']) {
            const original = console[level];
            console[level] = (...args) => {
              window.webkit.messageHandlers.console.postMessage(args.join(' '));
              original.apply(console, args);
            };
          }
          """,
        injectionTime: .atDocumentStart, forMainFrameOnly: true))
    configuration.userContentController.add(ConsoleLines(), name: "console")
    return WKWebView(frame: .zero, configuration: configuration)
  }()

  override func loadView() {
    view = webView
  }

  override func viewDidLoad() {
    super.viewDidLoad()
    // The gateway comes from the launch arguments, as iOS keeps a
    // "-gateway ws://localhost:8090" pair in the defaults. Without one the
    // page plays offline.
    var page = URLComponents()
    page.scheme = GameFiles.scheme
    page.host = "game"
    page.path = "/nanommo_client.html"
    if let gateway = UserDefaults.standard.string(forKey: "gateway") {
      page.queryItems = [URLQueryItem(name: "gateway", value: gateway)]
    }
    webView.load(URLRequest(url: page.url!))
  }

  // The game is laid out for a phone on its side.
  override var supportedInterfaceOrientations: UIInterfaceOrientationMask { .landscape }
}

// Serves the app's web/ folder at nanommo://game/, with the type of each file,
// which a file URL leaves out, and an origin of the page's own that lets it
// fetch its module and its data.
final class GameFiles: NSObject, WKURLSchemeHandler {
  static let scheme = "nanommo"

  private static let types = [
    "html": "text/html",
    "js": "text/javascript",
    "wasm": "application/wasm",
    "data": "application/octet-stream",
  ]

  func webView(_ webView: WKWebView, start task: any WKURLSchemeTask) {
    let url = task.request.url!
    let name = url.lastPathComponent
    let ext = (name as NSString).pathExtension
    guard
      let file = Bundle.main.url(
        forResource: (name as NSString).deletingPathExtension, withExtension: ext,
        subdirectory: "web"),
      let body = try? Data(contentsOf: file)
    else {
      task.didReceive(
        HTTPURLResponse(url: url, statusCode: 404, httpVersion: "HTTP/1.1", headerFields: [:])!)
      task.didFinish()
      return
    }
    let headers = [
      "Content-Type": GameFiles.types[ext] ?? "application/octet-stream",
      "Content-Length": String(body.count),
    ]
    task.didReceive(
      HTTPURLResponse(url: url, statusCode: 200, httpVersion: "HTTP/1.1", headerFields: headers)!)
    task.didReceive(body)
    task.didFinish()
  }

  // A file is sent whole in start, so a stop finds its task finished.
  func webView(_ webView: WKWebView, stop task: any WKURLSchemeTask) {}
}

// Prints the page's console lines on the app's standard output, a line at a
// time, so they show as they come.
final class ConsoleLines: NSObject, WKScriptMessageHandler {
  func userContentController(
    _ controller: WKUserContentController, didReceive message: WKScriptMessage
  ) {
    FileHandle.standardOutput.write(Data("\(message.body)\n".utf8))
  }
}
