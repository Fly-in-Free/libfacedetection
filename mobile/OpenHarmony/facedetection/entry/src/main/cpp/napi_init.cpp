#include <napi/native_api.h>
#include <hilog/log.h>
#include <multimedia/image_framework/image/pixelmap_native.h>
#include <multimedia/image_framework/image_pixel_map_mdk.h>
#include "facedetectcnn.h"
#include <opencv2/opencv.hpp>

#define TAG "libfacedetection"

// define the buffer size. Do not change the size!
#define DETECT_BUFFER_SIZE 0x9000

template <typename ParamsType, typename ResultType> struct async_work_ctx {
    napi_deferred deferred = nullptr;
    napi_async_work async_work = nullptr;
    ParamsType params;
    ResultType result;
};

struct FaceDetectionResultLandmarkPoint {
    int x;
    int y;
};

struct FaceDetectionResult {
    int confidence;
    int x;
    int y;
    int w;
    int h;
    std::vector<FaceDetectionResultLandmarkPoint> landmarks;
};

using FaceDetectionCtx = async_work_ctx<NativePixelMap *, std::vector<FaceDetectionResult>>;

static napi_value NAPI_Global_detectFaces(napi_env env, napi_callback_info info) {

    OH_LOG_Print(LOG_APP, LOG_INFO, 0x6000, TAG, "NAPI_Global_detectFaces enter");

    // Read napi function call params
    size_t argc = 1;
    napi_value argv[1] = {nullptr};
    napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr);
    auto ctx = new FaceDetectionCtx();

    // Read Pixelmap object
    ctx->params = OH_PixelMap_InitNativePixelMap(env, argv[0]);

    napi_value promise = nullptr;
    napi_create_promise(env, &ctx->deferred, &promise);

    napi_value resourceName = nullptr;
    napi_create_string_utf8(env, "NAPI_Global_detectFaces", NAPI_AUTO_LENGTH, &resourceName);

    auto execute = [](napi_env env, void *data) -> void {
        auto ctx = reinterpret_cast<FaceDetectionCtx *>(data);

        // transform PixelMap into OpenCV::Mat

        OhosPixelMapInfos pixelMapInfo;
        if (OH_PixelMap_GetImageInfo(ctx->params, &pixelMapInfo) != 0) {
            OH_LOG_Print(LOG_APP, LOG_ERROR, 0x6000, TAG, "NAPI_Global_detectFaces OH_PixelMap_GetImageInfo error");
            return;
        }
        void *pixels = nullptr;
        if (OH_PixelMap_AccessPixels(ctx->params, &pixels) != 0) {
            OH_LOG_Print(LOG_APP, LOG_ERROR, 0x6000, TAG, "NAPI_Global_detectFaces OH_PixelMap_AccessPixels error");
            return;
        }
        if (pixels == nullptr) {
            OH_LOG_Print(LOG_APP, LOG_ERROR, 0x6000, TAG, "NAPI_Global_detectFaces pixels == nullptr error");
            return;
        }
        cv::Mat temp(pixelMapInfo.height, pixelMapInfo.width, CV_8UC4, pixels);
        cv::Mat bgr;
        bgr.create(pixelMapInfo.height, pixelMapInfo.width, CV_8UC3);
        // convert to BGR
        cv::cvtColor(temp, bgr, cv::COLOR_RGBA2BGR);
        OH_PixelMap_UnAccessPixels(ctx->params);

        // call libfacedetection
        OH_LOG_Print(LOG_APP, LOG_INFO, 0x6000, TAG,
                     "NAPI_Global_detectFaces begin call, pixelMapInfo: %{public}u x %{public}u",
                     (unsigned int)pixelMapInfo.width, (unsigned int)pixelMapInfo.height);

        int *pResults = NULL;
        // pBuffer is used in the detection functions.
        // If you call functions in multiple threads, please create one buffer for each thread!
        unsigned char *pBuffer = (unsigned char *)malloc(DETECT_BUFFER_SIZE);
        std::memset(pBuffer, 0, DETECT_BUFFER_SIZE);

        ///////////////////////////////////////////
        // CNN face detection
        // Best detection rate
        //////////////////////////////////////////
        //!!! The input image must be a BGR one (three-channel)
        //!!! DO NOT RELEASE pResults !!!
        pResults = facedetect_cnn(pBuffer, (unsigned char *)(bgr.ptr(0)), bgr.cols, bgr.rows, (int)bgr.step);
        int numOfFaces = pResults ? *pResults : 0;
        OH_LOG_Print(LOG_APP, LOG_INFO, 0x6000, TAG, "NAPI_Global_detectFaces numOfFaces: %{public}d", numOfFaces);

        for (int i = 0; i < (pResults ? *pResults : 0); i++) {
            // match example rather than invalid value in android demo (142)
            short *p = ((short *)(pResults + 1)) + 16 * i;
            int confidence = p[0];
            int x = p[1];
            int y = p[2];
            int w = p[3];
            int h = p[4];
            OH_LOG_Print(LOG_APP, LOG_INFO, 0x6000, TAG,
                         "NAPI_Global_detectFaces face[%{public}d]: conf: %{public}d, x: %{public}d, y: %{public}d, w: "
                         "%{public}d, h: %{public}d",
                         i, confidence, x, y, w, h);

            if (confidence < 60 || confidence > 100) {
                // skip abnormal
                continue;
            }

            auto item = FaceDetectionResult{.confidence = confidence, .x = x, .y = y, .w = w, .h = h};

            for (int j = 5; j < 14; j += 2) {
                int p_x = p[j];
                int p_y = p[j + 1];
                OH_LOG_Print(
                    LOG_APP, LOG_INFO, 0x6000, TAG,
                    "NAPI_Global_detectFaces face[%{public}d]: landmark[%{public}d]: p_x: %{public}d, p_y: %{public}d",
                    i, j, p_x, p_y);

                auto point = FaceDetectionResultLandmarkPoint{
                    .x = p_x,
                    .y = p_y,
                };
                item.landmarks.push_back(point);
            }

            ctx->result.push_back(item);
        }

        // release the buffer
        free(pBuffer);
    };

    auto complete = [](napi_env env, napi_status status, void *data) -> void {
        // we are back to main thread, build JS object that matches Index.d.ts definition
        auto ctx = reinterpret_cast<FaceDetectionCtx *>(data);

        // the result array object
        napi_value results_array_napi = nullptr;
        napi_create_array_with_length(env, ctx->result.size(), &results_array_napi);

        for (uint32_t idx = 0; idx < ctx->result.size(); idx++) {
            // fill js result array
            auto it = ctx->result.at(idx);

            const char *result_keys[6] = {
                "confidence", "x", "y", "w", "h", "landmarks",
            };
            napi_value result_values[6] = {nullptr};

            napi_create_int32(env, it.confidence, &result_values[0]);
            napi_create_int32(env, it.x, &result_values[1]);
            napi_create_int32(env, it.y, &result_values[2]);
            napi_create_int32(env, it.w, &result_values[3]);
            napi_create_int32(env, it.h, &result_values[4]);

            napi_value landmarks_napi = nullptr;
            napi_create_array_with_length(env, it.landmarks.size(), &landmarks_napi);
            for (uint32_t landmark_idx = 0; landmark_idx < it.landmarks.size(); landmark_idx++) {
                // fill landmarks array
                const char *landmark_keys[2] = {"x", "y"};
                napi_value landmark_values[2] = {nullptr};
                napi_create_int32(env, it.landmarks.at(landmark_idx).x, &landmark_values[0]);
                napi_create_int32(env, it.landmarks.at(landmark_idx).y, &landmark_values[1]);

                napi_value landmark_item = nullptr;
                napi_create_object_with_named_properties(env, &landmark_item, 2, landmark_keys, landmark_values);
                napi_set_element(env, landmarks_napi, landmark_idx, landmark_item);
            }
            result_values[5] = landmarks_napi;

            napi_value result_item = nullptr;
            napi_create_object_with_named_properties(env, &result_item, 6, result_keys, result_values);
            napi_set_element(env, results_array_napi, idx, result_item);
        }

        napi_resolve_deferred(env, ctx->deferred, results_array_napi);

        // release async_work resources
        napi_delete_async_work(env, ctx->async_work);
        delete ctx;
    };

    napi_create_async_work(env, nullptr, resourceName, execute, complete, ctx, &ctx->async_work);
    napi_queue_async_work(env, ctx->async_work);
    return promise;
}

EXTERN_C_START
static napi_value Init(napi_env env, napi_value exports) {
    napi_property_descriptor desc[] = {
        {"detectFaces", nullptr, NAPI_Global_detectFaces, nullptr, nullptr, nullptr, napi_default, nullptr}};
    napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc);
    return exports;
}
EXTERN_C_END

static napi_module demoModule = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = Init,
    .nm_modname = "entry",
    .nm_priv = ((void *)0),
    .reserved = {0},
};

extern "C" __attribute__((constructor)) void RegisterEntryModule(void) { napi_module_register(&demoModule); }
