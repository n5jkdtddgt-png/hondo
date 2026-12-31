// Raw BGRA frames on stdin + a WAV file -> H.264/AAC MP4, with AVFoundation only.
// usage: encode_video <in.wav> <out.mp4> <width> <height> <fps>
import AVFoundation
let a = CommandLine.arguments
guard a.count == 6, let w = Int(a[3]), let h = Int(a[4]), let fps = Int32(a[5]) else { fatalError("usage: encode_video <in.wav> <out.mp4> <width> <height> <fps>") }
let out = URL(fileURLWithPath: a[2]); try? FileManager.default.removeItem(at: out)
let writer = try! AVAssetWriter(outputURL: out, fileType: .mp4); writer.shouldOptimizeForNetworkUse = true
let video = AVAssetWriterInput(mediaType: .video, outputSettings: [AVVideoCodecKey: AVVideoCodecType.h264, AVVideoWidthKey: w, AVVideoHeightKey: h,
    AVVideoCompressionPropertiesKey: [AVVideoAverageBitRateKey: 1_600_000, AVVideoProfileLevelKey: AVVideoProfileLevelH264HighAutoLevel],
    AVVideoColorPropertiesKey: [AVVideoColorPrimariesKey: AVVideoColorPrimaries_ITU_R_709_2, AVVideoTransferFunctionKey: AVVideoTransferFunction_ITU_R_709_2, AVVideoYCbCrMatrixKey: AVVideoYCbCrMatrix_ITU_R_709_2]])
let pixels = AVAssetWriterInputPixelBufferAdaptor(assetWriterInput: video, sourcePixelBufferAttributes: [kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32BGRA, kCVPixelBufferWidthKey as String: w, kCVPixelBufferHeightKey as String: h])
let asset = AVURLAsset(url: URL(fileURLWithPath: a[1])), track = asset.tracks(withMediaType: .audio)[0]
let reader = try! AVAssetReader(asset: asset)
let pcm = AVAssetReaderTrackOutput(track: track, outputSettings: [AVFormatIDKey: kAudioFormatLinearPCM, AVLinearPCMBitDepthKey: 16, AVLinearPCMIsFloatKey: false, AVLinearPCMIsBigEndianKey: false, AVLinearPCMIsNonInterleaved: false])
reader.add(pcm)
let audio = AVAssetWriterInput(mediaType: .audio, outputSettings: [AVFormatIDKey: kAudioFormatMPEG4AAC, AVSampleRateKey: 48000, AVNumberOfChannelsKey: 2, AVEncoderBitRateKey: 256_000])
writer.add(video); writer.add(audio); writer.startWriting(); writer.startSession(atSourceTime: .zero); reader.startReading()
let group = DispatchGroup(); group.enter()
audio.requestMediaDataWhenReady(on: DispatchQueue(label: "audio")) {
    while audio.isReadyForMoreMediaData { if let b = pcm.copyNextSampleBuffer() { audio.append(b) } else { audio.markAsFinished(); group.leave(); return } }
}
let size = w * h * 4; var n: Int64 = 0; let input = FileHandle.standardInput
while true {
    var d = Data(); while d.count < size { let part = input.readData(ofLength: size - d.count); if part.isEmpty { break }; d.append(part) }
    if d.count < size { break }
    while !video.isReadyForMoreMediaData { usleep(1000) }
    var b: CVPixelBuffer?; CVPixelBufferPoolCreatePixelBuffer(nil, pixels.pixelBufferPool!, &b)
    CVPixelBufferLockBaseAddress(b!, []); let row = CVPixelBufferGetBytesPerRow(b!), base = CVPixelBufferGetBaseAddress(b!)!
    d.withUnsafeBytes { p in for y in 0..<h { memcpy(base + y * row, p.baseAddress! + y * w * 4, w * 4) } }
    CVPixelBufferUnlockBaseAddress(b!, []); pixels.append(b!, withPresentationTime: CMTime(value: n, timescale: fps)); n += 1
}
video.markAsFinished(); group.wait()
let done = DispatchSemaphore(value: 0); writer.finishWriting { done.signal() }; done.wait()
print("\(n) frames, status \(writer.status == .completed ? "ok" : String(describing: writer.error))")
