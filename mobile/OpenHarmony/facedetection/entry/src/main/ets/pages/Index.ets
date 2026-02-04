import { hilog } from '@kit.PerformanceAnalysisKit';
import napiEntry from 'libentry.so';
import { photoAccessHelper } from '@kit.MediaLibraryKit';
import { image } from '@kit.ImageKit';
import fileIo from '@ohos.file.fs';

const DOMAIN = 0x0000
const TAG = 'FaceDetection'

@Entry
@Component
struct Index {
  build() {
    Row() {
      Column() {
        Button('detect faces')
          .width('100%')
          .height(40)
          .onClick(async () => await this.pickImagePixelMap())
      }
      .width('100%')
    }
    .height('100%')
  }

  private async pickImagePixelMap() {
    try {
      // openharmony picker
      const selectOpts = new photoAccessHelper.PhotoSelectOptions()
      selectOpts.MIMEType = photoAccessHelper.PhotoViewMIMETypes.IMAGE_TYPE
      selectOpts.maxSelectNumber = 1
      const photoPicker = new photoAccessHelper.PhotoViewPicker()
      const result = await photoPicker.select(selectOpts)
      const uri = result.photoUris[0]

      // openharmony API limitation, copy to sandbox first
      const tempPath = this.getUIContext().getHostContext()!.cacheDir + '/tempImage'
      const srcImage = await fileIo.open(uri, fileIo.OpenMode.READ_ONLY)
      const destImage = await fileIo.open(tempPath, fileIo.OpenMode.READ_WRITE | fileIo.OpenMode.CREATE)
      await fileIo.copyFile(srcImage.fd, destImage.fd)
      await fileIo.close(srcImage)
      await fileIo.close(destImage)

      // read pixelmap
      const imageSource = image.createImageSource(tempPath)
      const pixelMap = await imageSource.createPixelMap()

      // process pixelmap
      const results = await napiEntry.detectFaces(pixelMap)
      results.forEach((item, index) => {
        hilog.info(DOMAIN, TAG, `pickImagePixelMap result[${index}] = ${JSON.stringify(item)}`)
      })
      await imageSource.release()
    } catch (error) {
      let err: BusinessError<void> = error as BusinessError<void>
      hilog.error(DOMAIN, TAG, `pickImagePixelMap failed, error: ${err.code}, ${err.message}`)
    }
  }
}
