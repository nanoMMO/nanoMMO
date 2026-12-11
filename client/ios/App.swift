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
  private let webView = WKWebView(frame: .zero, configuration: WKWebViewConfiguration())

  override func loadView() {
    view = webView
  }

  override func viewDidLoad() {
    super.viewDidLoad()
    // The page by a file URL, with the folder it's in readable, as its
    // script, module and data are beside it.
    guard
      let page = Bundle.main.url(
        forResource: "nanommo_client", withExtension: "html", subdirectory: "web")
    else {
      fatalError("the app has no web/nanommo_client.html, so build it with a web build")
    }
    webView.loadFileURL(page, allowingReadAccessTo: page.deletingLastPathComponent())
  }

  // The game is laid out for a phone on its side.
  override var supportedInterfaceOrientations: UIInterfaceOrientationMask { .landscape }
}
