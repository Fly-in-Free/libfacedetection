import image from "@ohos.multimedia.image";

// 人脸检测坐标点
export interface FaceDetectionResultLandmarkPoint {
  x: number
  y: number
}

// 人脸检测结果
export interface FaceDetectionResult {
  // 置信度
  confidence: number
  // 人脸坐标
  x: number
  y: number
  w: number
  h: number
  // landmark
  landmarks: FaceDetectionResultLandmarkPoint[]
}

export const detectFaces: (image: image.PixelMap) => Promise<FaceDetectionResult[]>;