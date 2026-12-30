import AVFoundation
import SwiftUI
import UIKit

struct QRScannerScreen: View {
    @State private var scannedValue: String?
    @State private var cameraUnavailable = false

    var body: some View {
        VStack(spacing: 18) {
            Text("SCAN COOL COIN")
                .font(.system(size: 21, weight: .bold))
                .foregroundStyle(.white)
            Text("Scan a Cool Coin payment QR code. Check the address and amount before sending.")
                .font(.system(size: 14))
                .multilineTextAlignment(.center)
                .foregroundStyle(.secondary)
                .padding(.horizontal, 24)

            if cameraUnavailable {
                ContentUnavailableView("Camera unavailable",
                    systemImage: "camera.slash",
                    description: Text("Allow camera access in iPhone Settings to scan a QR code."))
            } else {
                QRCodeCameraPreview { value in
                    scannedValue = value
                }
                .frame(height: 330)
                .clipShape(RoundedRectangle(cornerRadius: 18))
                .padding(.horizontal, 18)
            }

            if let scannedValue {
                VStack(alignment: .leading, spacing: 8) {
                    Text("SCANNED CONTENT")
                        .font(.caption.bold())
                        .foregroundStyle(.green)
                    Text(scannedValue)
                        .font(.system(.footnote, design: .monospaced))
                        .foregroundStyle(.white)
                        .textSelection(.enabled)
                    Button("Scan Again") { self.scannedValue = nil }
                        .buttonStyle(.borderedProminent)
                        .tint(.green)
                        .foregroundStyle(.black)
                }
                .padding(16)
                .frame(maxWidth: .infinity, alignment: .leading)
                .background(Color(white: 0.08), in: RoundedRectangle(cornerRadius: 14))
                .padding(.horizontal, 18)
            }
            Spacer(minLength: 8)
        }
        .padding(.top, 28)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(Color.black.ignoresSafeArea())
        .task {
            let status = AVCaptureDevice.authorizationStatus(for: .video)
            if status == .denied || status == .restricted {
                cameraUnavailable = true
            }
        }
    }
}

private struct QRCodeCameraPreview: UIViewControllerRepresentable {
    let onCode: (String) -> Void

    func makeUIViewController(context: Context) -> QRPreviewController {
        let controller = QRPreviewController()
        controller.onCode = onCode
        return controller
    }

    func updateUIViewController(_ controller: QRPreviewController, context: Context) {
        controller.onCode = onCode
    }
}

private final class QRPreviewController: UIViewController, AVCaptureMetadataOutputObjectsDelegate {
    var onCode: ((String) -> Void)?
    private let session = AVCaptureSession()
    private var previewLayer: AVCaptureVideoPreviewLayer?
    private var didConfigure = false
    private var hasDeliveredCode = false

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = .black
        requestCameraAndConfigure()
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
        previewLayer?.frame = view.bounds
    }

    private func requestCameraAndConfigure() {
        switch AVCaptureDevice.authorizationStatus(for: .video) {
        case .authorized:
            configureSession()
        case .notDetermined:
            AVCaptureDevice.requestAccess(for: .video) { [weak self] granted in
                DispatchQueue.main.async {
                    if granted { self?.configureSession() }
                }
            }
        default:
            break
        }
    }

    private func configureSession() {
        guard !didConfigure,
              let camera = AVCaptureDevice.default(for: .video),
              let input = try? AVCaptureDeviceInput(device: camera),
              session.canAddInput(input) else { return }

        session.beginConfiguration()
        session.addInput(input)

        let output = AVCaptureMetadataOutput()
        guard session.canAddOutput(output) else {
            session.commitConfiguration()
            return
        }
        session.addOutput(output)
        output.setMetadataObjectsDelegate(self, queue: .main)
        output.metadataObjectTypes = [.qr]
        session.commitConfiguration()

        let layer = AVCaptureVideoPreviewLayer(session: session)
        layer.videoGravity = .resizeAspectFill
        view.layer.addSublayer(layer)
        previewLayer = layer
        didConfigure = true

        DispatchQueue.global(qos: .userInitiated).async { [session] in
            session.startRunning()
        }
    }

    func metadataOutput(_ output: AVCaptureMetadataOutput,
                        didOutput metadataObjects: [AVMetadataObject],
                        from connection: AVCaptureConnection) {
        guard !hasDeliveredCode,
              let object = metadataObjects.first as? AVMetadataMachineReadableCodeObject,
              object.type == .qr,
              let value = object.stringValue else { return }
        hasDeliveredCode = true
        session.stopRunning()
        onCode?(value)
    }

    deinit {
        if session.isRunning { session.stopRunning() }
    }
}
