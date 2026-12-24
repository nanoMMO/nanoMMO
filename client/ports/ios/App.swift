// Shell app with a WKWebView that runs the web build bundled in web/.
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
    // Allow audio without a user gesture.
    configuration.mediaTypesRequiringUserActionForPlayback = []
    // Forwards the page's console to stdout, for simctl launch --console.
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
    // The page handles the safe area with env(safe-area-inset-*).
    webView.scrollView.contentInsetAdjustmentBehavior = .never
    webView.scrollView.isScrollEnabled = false
    webView.scrollView.bounces = false
    webView.scrollView.bouncesZoom = false
    webView.isOpaque = false
    webView.backgroundColor = .black
    webView.scrollView.backgroundColor = .black
    webView.isInspectable = true
    return webView
  }()

  override func loadView() {
    webView.navigationDelegate = self
    view = webView
  }

  override func viewDidLoad() {
    super.viewDidLoad()
    // The launch arguments -gateway and -offline are available through UserDefaults.
    var page = URLComponents()
    page.scheme = GameFiles.scheme
    page.host = "game"
    page.path = "/nanommo_client.html"
    if let gateway = UserDefaults.standard.string(forKey: "gateway") {
      page.queryItems = [URLQueryItem(name: "gateway", value: gateway)]
    }
    if UserDefaults.standard.bool(forKey: "offline") {
      page.queryItems = (page.queryItems ?? []) + [URLQueryItem(name: "offline", value: "1")]
    }
    webView.load(URLRequest(url: page.url!))
  }

  // The keyboard needs the web view as first responder.
  func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
    webView.becomeFirstResponder()
  }

  override var supportedInterfaceOrientations: UIInterfaceOrientationMask { .landscape }
  override var prefersStatusBarHidden: Bool { true }
  override var prefersHomeIndicatorAutoHidden: Bool { true }
}

// Serves the bundle over a custom scheme. file:// URLs have no MIME type
// and no origin for fetch().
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

  // start() completes synchronously, so there's nothing to cancel.
  func webView(_ webView: WKWebView, stop task: any WKURLSchemeTask) {}
}

final class ConsoleLines: NSObject, WKScriptMessageHandler {
  func userContentController(
    _ controller: WKUserContentController, didReceive message: WKScriptMessage
  ) {
    FileHandle.standardOutput.write(Data("\(message.body)\n".utf8))
  }
}
