#include <android/bitmap.h>
#include <jni.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define NARABOX_COLOR_WHITE 0x00ffffffU
#define NARABOX_COLOR_BLACK 0x00000000U

enum NaraboxGCFunction {
    GCF_CLEAR = 0,
    GCF_AND = 1,
    GCF_AND_REVERSE = 2,
    GCF_COPY = 3,
    GCF_AND_INVERTED = 4,
    GCF_NO_OP = 5,
    GCF_XOR = 6,
    GCF_OR = 7,
    GCF_NOR = 8,
    GCF_EQUIV = 9,
    GCF_INVERT = 10,
    GCF_OR_REVERSE = 11,
    GCF_COPY_INVERTED = 12,
    GCF_OR_INVERTED = 13,
    GCF_NAND = 14,
    GCF_SET = 15
};

static uint32_t pack_rgb_color(jbyte r, jbyte g, jbyte b) {
    return ((uint32_t)(uint8_t)r << 16) | ((uint32_t)(uint8_t)g << 8) | (uint32_t)(uint8_t)b;
}

static void unpack_bgra_color(jint color, uint8_t bgra[4]) {
    uint32_t u = (uint32_t)color;
    bgra[0] = (uint8_t)(u & 0xffU);
    bgra[1] = (uint8_t)((u >> 8) & 0xffU);
    bgra[2] = (uint8_t)((u >> 16) & 0xffU);
    bgra[3] = 0xffU;
}

static uint32_t get_bitmap_bit(const uint8_t *line, size_t x) {
    uint8_t mask = (uint8_t)(1U << (x & 7U));
    return (line[x >> 3] & mask) != 0 ? 1U : 0U;
}

static size_t get_bitmap_byte_pad(size_t width) {
    return ((width + 31U) >> 5) << 2;
}

static uint32_t apply_gc_op(uint32_t srcColor, uint32_t dstColor, jint gcFunction) {
    switch (gcFunction) {
        case GCF_CLEAR:
            return NARABOX_COLOR_BLACK;
        case GCF_AND:
            return srcColor & dstColor;
        case GCF_AND_REVERSE:
            return srcColor & ~dstColor;
        case GCF_COPY:
            return srcColor;
        case GCF_AND_INVERTED:
            return ~srcColor & dstColor;
        case GCF_XOR:
            return srcColor ^ dstColor;
        case GCF_OR:
            return srcColor | dstColor;
        case GCF_NOR:
            return (~srcColor & ~dstColor) & NARABOX_COLOR_WHITE;
        case GCF_EQUIV:
            return (~srcColor ^ dstColor) & NARABOX_COLOR_WHITE;
        case GCF_INVERT:
            return (~dstColor) & NARABOX_COLOR_WHITE;
        case GCF_OR_REVERSE:
            return (srcColor | ~dstColor) & NARABOX_COLOR_WHITE;
        case GCF_COPY_INVERTED:
            return (~srcColor) & NARABOX_COLOR_WHITE;
        case GCF_OR_INVERTED:
            return (~srcColor | dstColor) & NARABOX_COLOR_WHITE;
        case GCF_NAND:
            return (~srcColor | ~dstColor) & NARABOX_COLOR_WHITE;
        case GCF_SET:
            return NARABOX_COLOR_WHITE;
        case GCF_NO_OP:
        default:
            return dstColor;
    }
}

static bool rect_in_bounds(
    int64_t x,
    int64_t y,
    int64_t width,
    int64_t height,
    int64_t stride,
    jlong capacity) {
    uint64_t lastRow;
    uint64_t endPixels;
    uint64_t endBytes;

    if (x < 0 || y < 0 || width <= 0 || height <= 0 || stride <= 0 || capacity <= 0) {
        return false;
    }

    if (x + width > stride) {
        return false;
    }

    lastRow = (uint64_t)(y + height - 1);
    endPixels = lastRow * (uint64_t)stride + (uint64_t)(x + width);
    if (endPixels > UINT64_MAX / 4ULL) {
        return false;
    }

    endBytes = endPixels * 4ULL;
    return endBytes <= (uint64_t)capacity;
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_Drawable_drawBitmap(
    JNIEnv *env,
    jclass cls,
    jshort width,
    jshort height,
    jobject srcData,
    jobject dstData) {
    const uint8_t *srcAddr;
    uint8_t *dstAddr;
    jlong srcCap;
    jlong dstCap;
    size_t w;
    size_t h;
    size_t srcStride;
    uint64_t reqSrcBytes;
    uint64_t reqDstBytes;
    size_t y;
    size_t x;

    (void)cls;

    if (width <= 0 || height <= 0 || srcData == NULL || dstData == NULL) {
        return;
    }

    srcAddr = (const uint8_t *)(*env)->GetDirectBufferAddress(env, srcData);
    dstAddr = (uint8_t *)(*env)->GetDirectBufferAddress(env, dstData);
    srcCap = (*env)->GetDirectBufferCapacity(env, srcData);
    dstCap = (*env)->GetDirectBufferCapacity(env, dstData);
    if (srcAddr == NULL || dstAddr == NULL || srcCap < 0 || dstCap < 0) {
        return;
    }

    w = (size_t)width;
    h = (size_t)height;
    srcStride = get_bitmap_byte_pad(w);
    reqSrcBytes = (uint64_t)srcStride * (uint64_t)h;
    reqDstBytes = (uint64_t)w * (uint64_t)h * 4ULL;
    if (reqSrcBytes > (uint64_t)srcCap || reqDstBytes > (uint64_t)dstCap) {
        return;
    }

    for (y = 0; y < h; y++) {
        const uint8_t *srcRow = srcAddr + y * srcStride;
        uint8_t *dstRow = dstAddr + y * w * 4U;
        for (x = 0; x < w; x++) {
            uint32_t pixel = get_bitmap_bit(srcRow, x) ? NARABOX_COLOR_WHITE : NARABOX_COLOR_BLACK;
            memcpy(dstRow + x * 4U, &pixel, sizeof(pixel));
        }
    }
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_Drawable_copyArea(
    JNIEnv *env,
    jclass cls,
    jshort srcX,
    jshort srcY,
    jshort dstX,
    jshort dstY,
    jshort width,
    jshort height,
    jshort srcStride,
    jshort dstStride,
    jobject srcData,
    jobject dstData) {
    const uint8_t *srcAddr;
    uint8_t *dstAddr;
    jlong srcCap;
    jlong dstCap;
    size_t rowBytes;
    size_t srcStrideBytes;
    size_t dstStrideBytes;
    int64_t y;

    (void)cls;

    if (srcData == NULL || dstData == NULL) {
        return;
    }

    srcAddr = (const uint8_t *)(*env)->GetDirectBufferAddress(env, srcData);
    dstAddr = (uint8_t *)(*env)->GetDirectBufferAddress(env, dstData);
    srcCap = (*env)->GetDirectBufferCapacity(env, srcData);
    dstCap = (*env)->GetDirectBufferCapacity(env, dstData);
    if (srcAddr == NULL || dstAddr == NULL) {
        return;
    }

    if (!rect_in_bounds(srcX, srcY, width, height, srcStride, srcCap) ||
        !rect_in_bounds(dstX, dstY, width, height, dstStride, dstCap)) {
        return;
    }

    rowBytes = (size_t)width * 4U;
    if (srcX == 0 && srcY == 0 && dstX == 0 && dstY == 0 &&
        srcStride == width && dstStride == width) {
        memmove(dstAddr, srcAddr, rowBytes * (size_t)height);
        return;
    }

    srcStrideBytes = (size_t)srcStride * 4U;
    dstStrideBytes = (size_t)dstStride * 4U;

    if (srcAddr == dstAddr && dstY > srcY) {
        for (y = (int64_t)height - 1; y >= 0; y--) {
            const uint8_t *srcRow = srcAddr + ((size_t)(y + srcY) * srcStrideBytes) + ((size_t)srcX * 4U);
            uint8_t *dstRow = dstAddr + ((size_t)(y + dstY) * dstStrideBytes) + ((size_t)dstX * 4U);
            memmove(dstRow, srcRow, rowBytes);
        }
    } else {
        for (y = 0; y < (int64_t)height; y++) {
            const uint8_t *srcRow = srcAddr + ((size_t)(y + srcY) * srcStrideBytes) + ((size_t)srcX * 4U);
            uint8_t *dstRow = dstAddr + ((size_t)(y + dstY) * dstStrideBytes) + ((size_t)dstX * 4U);
            memmove(dstRow, srcRow, rowBytes);
        }
    }
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_Drawable_copyAreaOp(
    JNIEnv *env,
    jclass cls,
    jshort srcX,
    jshort srcY,
    jshort dstX,
    jshort dstY,
    jshort width,
    jshort height,
    jshort srcStride,
    jshort dstStride,
    jobject srcData,
    jobject dstData,
    jint gcFunction) {
    const uint8_t *srcAddr;
    uint8_t *dstAddr;
    jlong srcCap;
    jlong dstCap;
    int reverseY;
    int reverseX;
    int64_t yStep;
    int64_t xStep;
    int64_t yStart;
    int64_t yEnd;
    int64_t xStart;
    int64_t xEnd;
    int64_t y;
    int64_t x;

    (void)cls;

    if (srcData == NULL || dstData == NULL) {
        return;
    }

    srcAddr = (const uint8_t *)(*env)->GetDirectBufferAddress(env, srcData);
    dstAddr = (uint8_t *)(*env)->GetDirectBufferAddress(env, dstData);
    srcCap = (*env)->GetDirectBufferCapacity(env, srcData);
    dstCap = (*env)->GetDirectBufferCapacity(env, dstData);
    if (srcAddr == NULL || dstAddr == NULL) {
        return;
    }

    if (!rect_in_bounds(srcX, srcY, width, height, srcStride, srcCap) ||
        !rect_in_bounds(dstX, dstY, width, height, dstStride, dstCap)) {
        return;
    }

    reverseY = (srcAddr == dstAddr && dstY > srcY) ? 1 : 0;
    reverseX = (srcAddr == dstAddr && dstY == srcY && dstX > srcX) ? 1 : 0;

    yStart = reverseY ? ((int64_t)height - 1) : 0;
    yEnd = reverseY ? -1 : (int64_t)height;
    yStep = reverseY ? -1 : 1;

    xStart = reverseX ? ((int64_t)width - 1) : 0;
    xEnd = reverseX ? -1 : (int64_t)width;
    xStep = reverseX ? -1 : 1;

    for (y = yStart; y != yEnd; y += yStep) {
        for (x = xStart; x != xEnd; x += xStep) {
            size_t si = (((size_t)(y + srcY) * (size_t)srcStride) + (size_t)(x + srcX)) * 4U;
            size_t di = (((size_t)(y + dstY) * (size_t)dstStride) + (size_t)(x + dstX)) * 4U;
            uint32_t srcColor = ((uint32_t)srcAddr[si] << 16) |
                                ((uint32_t)srcAddr[si + 1U] << 8) |
                                (uint32_t)srcAddr[si + 2U];
            uint32_t dstColor = ((uint32_t)dstAddr[di] << 16) |
                                ((uint32_t)dstAddr[di + 1U] << 8) |
                                (uint32_t)dstAddr[di + 2U];
            uint32_t outColor = apply_gc_op(srcColor, dstColor, gcFunction);

            dstAddr[di] = (uint8_t)((outColor >> 16) & 0xffU);
            dstAddr[di + 1U] = (uint8_t)((outColor >> 8) & 0xffU);
            dstAddr[di + 2U] = (uint8_t)(outColor & 0xffU);
        }
    }
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_Drawable_fillRect(
    JNIEnv *env,
    jclass cls,
    jshort x,
    jshort y,
    jshort width,
    jshort height,
    jint color,
    jshort stride,
    jobject data) {
    uint8_t *dataAddr;
    jlong capacity;
    uint8_t bgra[4];
    size_t rowBytes;
    size_t strideBytes;
    uint8_t *firstRow;
    size_t col;
    size_t row;

    (void)cls;

    if (data == NULL) {
        return;
    }

    dataAddr = (uint8_t *)(*env)->GetDirectBufferAddress(env, data);
    capacity = (*env)->GetDirectBufferCapacity(env, data);
    if (dataAddr == NULL || !rect_in_bounds(x, y, width, height, stride, capacity)) {
        return;
    }

    unpack_bgra_color(color, bgra);
    rowBytes = (size_t)width * 4U;
    strideBytes = (size_t)stride * 4U;
    firstRow = dataAddr + ((size_t)y * strideBytes) + ((size_t)x * 4U);

    for (col = 0; col < (size_t)width; col++) {
        memcpy(firstRow + col * 4U, bgra, 4U);
    }

    for (row = 1U; row < (size_t)height; row++) {
        uint8_t *dstRow = firstRow + row * strideBytes;
        memcpy(dstRow, firstRow, rowBytes);
    }
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_Drawable_drawLine(
    JNIEnv *env,
    jclass cls,
    jshort x0,
    jshort y0,
    jshort x1,
    jshort y1,
    jint color,
    jshort lineWidth,
    jshort stride,
    jobject data) {
    uint8_t *dataAddr;
    jlong capacity;
    uint8_t bgra[4];
    uint8_t stackBrush[256];
    int cx;
    int cy;
    int tx;
    int ty;
    int dx;
    int dy;
    int sx;
    int sy;
    int err;
    size_t lw;
    size_t strideBytes;
    size_t brushBytes;
    size_t i;

    (void)cls;

    if (data == NULL || lineWidth <= 0 || stride <= 0) {
        return;
    }

    dataAddr = (uint8_t *)(*env)->GetDirectBufferAddress(env, data);
    capacity = (*env)->GetDirectBufferCapacity(env, data);
    if (dataAddr == NULL || capacity <= 0) {
        return;
    }

    unpack_bgra_color(color, bgra);
    lw = (size_t)lineWidth;
    strideBytes = (size_t)stride * 4U;
    brushBytes = lw * 4U;

    if (brushBytes <= sizeof(stackBrush)) {
        for (i = 0; i < lw; i++) {
            memcpy(stackBrush + i * 4U, bgra, 4U);
        }
    }

    cx = (int)x0;
    cy = (int)y0;
    tx = (int)x1;
    ty = (int)y1;
    dx = abs(tx - cx);
    dy = -abs(ty - cy);
    sx = cx < tx ? 1 : -1;
    sy = cy < ty ? 1 : -1;
    err = dx + dy;

    while (true) {
        if (rect_in_bounds(cx, cy, (int64_t)lw, (int64_t)lw, stride, capacity)) {
            uint8_t *dstBase = dataAddr + ((size_t)cy * strideBytes) + ((size_t)cx * 4U);
            if (brushBytes <= sizeof(stackBrush)) {
                for (i = 0; i < lw; i++) {
                    memcpy(dstBase + i * strideBytes, stackBrush, brushBytes);
                }
            } else {
                size_t col;
                for (col = 0; col < lw; col++) {
                    memcpy(dstBase + col * 4U, bgra, 4U);
                }
                for (i = 1U; i < lw; i++) {
                    memcpy(dstBase + i * strideBytes, dstBase, brushBytes);
                }
            }
        }

        if (cx == tx && cy == ty) {
            break;
        }

        {
            int e2 = err * 2;
            if (e2 >= dy) {
                err += dy;
                cx += sx;
            }
            if (e2 <= dx) {
                err += dx;
                cy += sy;
            }
        }
    }
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_Drawable_drawAlphaMaskedBitmap(
    JNIEnv *env,
    jclass cls,
    jbyte foreRed,
    jbyte foreGreen,
    jbyte foreBlue,
    jbyte backRed,
    jbyte backGreen,
    jbyte backBlue,
    jobject srcData,
    jobject maskData,
    jobject dstData) {
    const uint8_t *srcAddr;
    const uint8_t *maskAddr;
    uint8_t *dstAddr;
    jlong srcCap;
    jlong maskCap;
    jlong dstCap;
    jlong minCap;
    size_t pixelCount;
    uint32_t foreColor;
    uint32_t backColor;
    size_t i;

    (void)cls;

    if (srcData == NULL || maskData == NULL || dstData == NULL) {
        return;
    }

    srcAddr = (const uint8_t *)(*env)->GetDirectBufferAddress(env, srcData);
    maskAddr = (const uint8_t *)(*env)->GetDirectBufferAddress(env, maskData);
    dstAddr = (uint8_t *)(*env)->GetDirectBufferAddress(env, dstData);
    srcCap = (*env)->GetDirectBufferCapacity(env, srcData);
    maskCap = (*env)->GetDirectBufferCapacity(env, maskData);
    dstCap = (*env)->GetDirectBufferCapacity(env, dstData);
    if (srcAddr == NULL || maskAddr == NULL || dstAddr == NULL ||
        srcCap <= 0 || maskCap <= 0 || dstCap <= 0) {
        return;
    }

    minCap = dstCap;
    if (srcCap < minCap) {
        minCap = srcCap;
    }
    if (maskCap < minCap) {
        minCap = maskCap;
    }

    pixelCount = (size_t)(minCap / 4);
    foreColor = pack_rgb_color(foreRed, foreGreen, foreBlue) | 0xff000000U;
    backColor = pack_rgb_color(backRed, backGreen, backBlue) | 0xff000000U;

    for (i = 0; i < pixelCount; i++) {
        uint32_t maskPixel;
        uint32_t srcPixel;
        uint32_t outPixel;

        memcpy(&maskPixel, maskAddr + i * 4U, sizeof(maskPixel));
        if (maskPixel == NARABOX_COLOR_WHITE) {
            memcpy(&srcPixel, srcAddr + i * 4U, sizeof(srcPixel));
            outPixel = (srcPixel == NARABOX_COLOR_WHITE) ? foreColor : backColor;
        } else {
            outPixel = 0x00000000U;
        }
        memcpy(dstAddr + i * 4U, &outPixel, sizeof(outPixel));
    }
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_Drawable_fromBitmap(
    JNIEnv *env,
    jclass cls,
    jobject bitmap,
    jobject data) {
    uint8_t *dstAddr;
    jlong dstCap;
    AndroidBitmapInfo info;
    void *rawPixels = NULL;
    const uint8_t *srcPixels;
    uint64_t rowBytes;
    uint64_t totalBytes;
    uint32_t y;

    (void)cls;

    if (bitmap == NULL || data == NULL) {
        return;
    }

    dstAddr = (uint8_t *)(*env)->GetDirectBufferAddress(env, data);
    dstCap = (*env)->GetDirectBufferCapacity(env, data);
    if (dstAddr == NULL || dstCap <= 0) {
        return;
    }

    if (AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS) {
        return;
    }

    if (info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.width == 0 || info.height == 0) {
        return;
    }

    rowBytes = (uint64_t)info.width * 4ULL;
    totalBytes = rowBytes * (uint64_t)info.height;
    if ((uint64_t)info.stride < rowBytes || totalBytes > (uint64_t)dstCap) {
        return;
    }

    if (AndroidBitmap_lockPixels(env, bitmap, &rawPixels) != ANDROID_BITMAP_RESULT_SUCCESS ||
        rawPixels == NULL) {
        return;
    }

    srcPixels = (const uint8_t *)rawPixels;
    for (y = 0; y < info.height; y++) {
        memcpy(dstAddr + (size_t)y * (size_t)rowBytes,
               srcPixels + (size_t)y * (size_t)info.stride,
               (size_t)rowBytes);
    }

    (void)AndroidBitmap_unlockPixels(env, bitmap);
}

JNIEXPORT void JNICALL
Java_com_narabox_wincompat_xserver_Pixmap_toBitmap(
    JNIEnv *env,
    jclass cls,
    jobject colorData,
    jobject maskData,
    jobject bitmap) {
    const uint8_t *colorAddr;
    const uint8_t *maskAddr = NULL;
    jlong colorCap;
    jlong maskCap = 0;
    AndroidBitmapInfo info;
    void *rawPixels = NULL;
    uint8_t *dstPixels;
    uint64_t rowBytes;
    uint64_t totalBytes;
    uint32_t y;
    uint32_t x;

    (void)cls;

    if (colorData == NULL || bitmap == NULL) {
        return;
    }

    colorAddr = (const uint8_t *)(*env)->GetDirectBufferAddress(env, colorData);
    colorCap = (*env)->GetDirectBufferCapacity(env, colorData);
    if (colorAddr == NULL || colorCap <= 0) {
        return;
    }

    if (maskData != NULL) {
        maskAddr = (const uint8_t *)(*env)->GetDirectBufferAddress(env, maskData);
        maskCap = (*env)->GetDirectBufferCapacity(env, maskData);
        if (maskAddr == NULL || maskCap <= 0) {
            maskAddr = NULL;
        }
    }

    if (AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS) {
        return;
    }

    if (info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.width == 0 || info.height == 0) {
        return;
    }

    rowBytes = (uint64_t)info.width * 4ULL;
    totalBytes = rowBytes * (uint64_t)info.height;
    if ((uint64_t)info.stride < rowBytes || totalBytes > (uint64_t)colorCap) {
        return;
    }
    if (maskAddr != NULL && totalBytes > (uint64_t)maskCap) {
        return;
    }

    if (AndroidBitmap_lockPixels(env, bitmap, &rawPixels) != ANDROID_BITMAP_RESULT_SUCCESS ||
        rawPixels == NULL) {
        return;
    }

    dstPixels = (uint8_t *)rawPixels;
    for (y = 0; y < info.height; y++) {
        const uint8_t *srcRow = colorAddr + (size_t)y * (size_t)rowBytes;
        const uint8_t *maskRow = maskAddr != NULL ? (maskAddr + (size_t)y * (size_t)rowBytes) : NULL;
        uint8_t *dstRow = dstPixels + (size_t)y * (size_t)info.stride;
        for (x = 0; x < info.width; x++) {
            size_t off = (size_t)x * 4U;
            dstRow[off + 0U] = srcRow[off + 2U];
            dstRow[off + 1U] = srcRow[off + 1U];
            dstRow[off + 2U] = srcRow[off + 0U];
            dstRow[off + 3U] = maskRow != NULL ? maskRow[off + 0U] : srcRow[off + 3U];
        }
    }

    (void)AndroidBitmap_unlockPixels(env, bitmap);
}
