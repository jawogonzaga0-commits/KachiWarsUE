// Kachi Wars — Pixel Streaming 2 Web Client (MOBA-tuned: HoveringMouse + Right-Click + AutoConnect)

export * from '@epicgames-ps/lib-pixelstreamingfrontend-ue5.8';
export * from '@epicgames-ps/lib-pixelstreamingfrontend-ui-ue5.8';
import { Config, PixelStreaming, Logger, LogLevel } from '@epicgames-ps/lib-pixelstreamingfrontend-ue5.8';
import { Application, PixelStreamingApplicationStyle } from '@epicgames-ps/lib-pixelstreamingfrontend-ui-ue5.8';

const PixelStreamingApplicationStyles = new PixelStreamingApplicationStyle();
PixelStreamingApplicationStyles.applyStyleSheet();

declare global {
    interface Window { pixelStreaming: PixelStreaming; }
}

document.body.onload = function() {
    document.title = 'Kachi Wars — PC Worth MOBA Arena';
    Logger.InitLogging(LogLevel.Warning, true);

    // MOBA defaults: HoveringMouse (unlocked cursor for right-click move & HUD clicks),
    // SuppressBrowserKeys (so Tab scoreboard & Space Flash Step stay inside the game).
    const config = new Config({
        useUrlParams: true,
        initialSettings: {
            AutoConnect: true,
            AutoPlayVideo: true,
            HoveringMouse: true,
            MatchViewportRes: false,
            SuppressBrowserKeys: true,
            StartVideoMuted: false,
            UseMic: false,
            KeyboardInput: true,
            MouseInput: true,
            TouchInput: true,
            GamepadInput: true
        }
    });

    // Prevent browser context menu on right-click so MOBA move/attack orders work cleanly
    window.addEventListener('contextmenu', (e) => e.preventDefault());

    const stream = new PixelStreaming(config);
    const application = new Application({
        stream,
        onColorModeChanged: (isLightMode) => PixelStreamingApplicationStyles.setColorMode(isLightMode)
    });
    document.body.appendChild(application.rootElement);

    window.pixelStreaming = stream;
};
