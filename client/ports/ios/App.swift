// A WKWebView that plays the web build's page, from the app's web/ folder.
import UIKit
import WebKit

@main
final class AppDelegate: UIResponder, UIApplicationDelegate {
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

final class GameViewController: UIViewController, WKNavigationDelegate {
  private lazy var webView: WKWebView = {
    let configuration = WKWebViewConfiguration()
    configuration.setURLSchemeHandler(GameFiles(), forURLScheme: GameFiles.scheme)
    // Lets the sound start before the player's first tap.
    configuration.mediaTypesRequiringUserActionForPlayback = []
    // For xcrun simctl launch --console to show the page's console.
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
    let webView = WKWebView(frame: .zero, configuration: configuration)
    // The page keeps clear of the cutout by its own safe area.
    webView.scrollView.contentInsetAdjustmentBehavior = .never
    webView.scrollView.isScrollEnabled = false
    webView.scrollView.bounces = false
    webView.scrollView.bouncesZoom = false
    webView.isOpaque = false
    webView.backgroundColor = .black
    webView.scrollView.backgroundColor = .black
    // For Safari's Web Inspector.
    webView.isInspectable = true
    return webView
  }()

  override func loadView() {
    webView.navigationDelegate = self
    view = webView
  }

  override func viewDidLoad() {
    super.viewDidLoad()
    // iOS keeps the launch argument -gateway in the defaults.
    var page = URLComponents()
    page.scheme = GameFiles.scheme
    page.host = "game"
    page.path = "/nanommo_client.html"
    if let gateway = UserDefaults.standard.string(forKey: "gateway") {
      page.queryItems = [URLQueryItem(name: "gateway", value: gateway)]
    }
    webView.load(URLRequest(url: page.url!))
  }

  // iOS shows a keyboard for the first responder alone.
  func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
    webView.becomeFirstResponder()
  }

  override var supportedInterfaceOrientations: UIInterfaceOrientationMask { .landscape }
  override var prefersStatusBarHidden: Bool { true }
  override var prefersHomeIndicatorAutoHidden: Bool { true }
}

// A file URL has no type, and no origin to fetch from.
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

  // A file is sent whole in start, which leaves none to stop.
  func webView(_ webView: WKWebView, stop task: any WKURLSchemeTask) {}
}

// Flushed a line at a time, for them to show as they come.
final class ConsoleLines: NSObject, WKScriptMessageHandler {
  func userContentController(
    _ controller: WKUserContentController, didReceive message: WKScriptMessage
  ) {
    FileHandle.standardOutput.write(Data("\(message.body)\n".utf8))
  }
}
