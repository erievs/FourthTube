#include "headers.hpp"
#include <csetjmp>
#include <cstdio>
#include <jpeglib.h>
#include <png.h>

static inline void rgb888_row_to_rgb565(const u8 *src, u16 *dst, int width) {
	for (int x = 0; x < width; x++) {
		u16 r = src[x * 3 + 0];
		u16 g = src[x * 3 + 1];
		u16 b = src[x * 3 + 2];
		dst[x] = ((r & 0b11111000) << 8) | ((g & 0b11111100) << 3) | (b >> 3);
	}
}

namespace {

struct JpegErrorMgr {
	jpeg_error_mgr pub;
	jmp_buf setjmp_buffer;
	char msg[JMSG_LENGTH_MAX];
};

void jpeg_error_exit_cb(j_common_ptr cinfo) {
	auto *err = reinterpret_cast<JpegErrorMgr *>(cinfo->err);
	cinfo->err->format_message(cinfo, err->msg);
	longjmp(err->setjmp_buffer, 1);
}

void jpeg_output_message_cb(j_common_ptr) {
	// Suppress stderr spam on 3DS for mildly malformed JPEGs
}

u8 *decode_jpeg(const u8 *input, size_t input_len, int *width, int *height) {
	jpeg_decompress_struct cinfo;
	JpegErrorMgr jerr;
	jerr.msg[0] = '\0';

	u8 *volatile bgr_image = NULL;
	u8 *volatile row_buf = NULL;

	cinfo.err = jpeg_std_error(&jerr.pub);
	jerr.pub.error_exit = jpeg_error_exit_cb;
	jerr.pub.output_message = jpeg_output_message_cb;

	if (setjmp(jerr.setjmp_buffer)) {
		logger.error("image-dec", "libjpeg failed : " + std::string(jerr.msg));
		free(row_buf);
		free(bgr_image);
		jpeg_destroy_decompress(&cinfo);
		return NULL;
	}

	jpeg_create_decompress(&cinfo);
	jpeg_mem_src(&cinfo, input, input_len);
	jpeg_read_header(&cinfo, TRUE);

	cinfo.out_color_space = JCS_RGB;
	// Downscale oversized JPEGs on the fly to fit PICA200 1024x1024 max texture size and save RAM
	if (cinfo.image_width > 1024 || cinfo.image_height > 1024) {
		cinfo.scale_num = 1;
		cinfo.scale_denom = (cinfo.image_width > 2048 || cinfo.image_height > 2048) ? 4 : 2;
	}

	jpeg_start_decompress(&cinfo);

	int out_w = (int)cinfo.output_width;
	int out_h = (int)cinfo.output_height;
	if (out_w <= 0 || out_h <= 0 || cinfo.output_components != 3) {
		logger.error("image-dec", "libjpeg unsupported output format");
		jpeg_destroy_decompress(&cinfo);
		return NULL;
	}

	bgr_image = (u8 *)malloc((size_t)out_w * out_h * 2);
	row_buf = (u8 *)malloc((size_t)out_w * 3);
	if (!bgr_image || !row_buf) {
		logger.error("image-dec", "libjpeg out of memory");
		free(row_buf);
		free(bgr_image);
		jpeg_destroy_decompress(&cinfo);
		return NULL;
	}

	u16 *out_rows = (u16 *)bgr_image;
	JSAMPROW row_ptr = row_buf;
	while (cinfo.output_scanline < cinfo.output_height) {
		int y = (int)cinfo.output_scanline;
		jpeg_read_scanlines(&cinfo, &row_ptr, 1);
		rgb888_row_to_rgb565(row_buf, out_rows + (size_t)y * out_w, out_w);
	}

	jpeg_finish_decompress(&cinfo);
	jpeg_destroy_decompress(&cinfo);
	free(row_buf);

	*width = out_w;
	*height = out_h;
	return bgr_image;
}

struct PngMemReader {
	const u8 *data;
	size_t size;
	size_t offset;
};

void png_read_from_mem(png_structp png_ptr, png_bytep out_bytes, png_size_t byte_count) {
	auto *reader = static_cast<PngMemReader *>(png_get_io_ptr(png_ptr));
	if (!reader || reader->offset + byte_count > reader->size) {
		png_error(png_ptr, "Unexpected EOF while reading PNG");
		return;
	}
	memcpy(out_bytes, reader->data + reader->offset, byte_count);
	reader->offset += byte_count;
}

void png_error_cb(png_structp png_ptr, png_const_charp error_msg) {
	logger.error("image-dec", "libpng failed : " + std::string(error_msg ? error_msg : "unknown"));
	longjmp(png_jmpbuf(png_ptr), 1);
}

void png_warning_cb(png_structp, png_const_charp) {
	// Suppress stderr spam on 3DS
}

u8 *decode_png(const u8 *input, size_t input_len, int *width, int *height) {
	png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, png_error_cb, png_warning_cb);
	if (!png_ptr) {
		return NULL;
	}
	png_infop info_ptr = png_create_info_struct(png_ptr);
	if (!info_ptr) {
		png_destroy_read_struct(&png_ptr, NULL, NULL);
		return NULL;
	}

	u8 *volatile bgr_image = NULL;
	u8 *volatile row_buf = NULL;
	u8 *volatile full_rgb = NULL;
	png_bytep *volatile row_ptrs = NULL;

	if (setjmp(png_jmpbuf(png_ptr))) {
		free(row_ptrs);
		free(full_rgb);
		free(row_buf);
		free(bgr_image);
		png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
		return NULL;
	}

	PngMemReader reader = {input, input_len, 0};
	png_set_read_fn(png_ptr, &reader, png_read_from_mem);
	png_read_info(png_ptr, info_ptr);

	png_uint_32 out_w = png_get_image_width(png_ptr, info_ptr);
	png_uint_32 out_h = png_get_image_height(png_ptr, info_ptr);
	int color_type = png_get_color_type(png_ptr, info_ptr);
	int bit_depth = png_get_bit_depth(png_ptr, info_ptr);
	int interlace_type = png_get_interlace_type(png_ptr, info_ptr);

	if (out_w == 0 || out_h == 0) {
		png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
		return NULL;
	}

	if (bit_depth == 16) {
		png_set_strip_16(png_ptr);
	}
	if (color_type == PNG_COLOR_TYPE_PALETTE) {
		png_set_palette_to_rgb(png_ptr);
	}
	if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8) {
		png_set_expand_gray_1_2_4_to_8(png_ptr);
	}
	if (color_type == PNG_COLOR_TYPE_GRAY || color_type == PNG_COLOR_TYPE_GRAY_ALPHA) {
		png_set_gray_to_rgb(png_ptr);
	}
	if (color_type & PNG_COLOR_MASK_ALPHA) {
		png_set_strip_alpha(png_ptr);
	}
	if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS)) {
		// Drop transparency chunk cleanly since output is RGB565
		png_set_tRNS_to_alpha(png_ptr);
		png_set_strip_alpha(png_ptr);
	}

	png_read_update_info(png_ptr, info_ptr);
	size_t rowbytes = png_get_rowbytes(png_ptr, info_ptr);
	if (rowbytes < (size_t)out_w * 3) {
		png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
		return NULL;
	}

	bgr_image = (u8 *)malloc((size_t)out_w * out_h * 2);
	if (!bgr_image) {
		logger.error("image-dec", "libpng out of memory");
		png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
		return NULL;
	}

	u16 *out_rows = (u16 *)bgr_image;
	if (interlace_type == PNG_INTERLACE_NONE) {
		row_buf = (u8 *)malloc(rowbytes);
		if (!row_buf) {
			logger.error("image-dec", "libpng row out of memory");
			free(bgr_image);
			png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
			return NULL;
		}
		for (png_uint_32 y = 0; y < out_h; y++) {
			png_read_row(png_ptr, row_buf, NULL);
			rgb888_row_to_rgb565(row_buf, out_rows + (size_t)y * out_w, (int)out_w);
		}
		free(row_buf);
		row_buf = NULL;
	} else {
		full_rgb = (u8 *)malloc(rowbytes * out_h);
		row_ptrs = (png_bytep *)malloc(sizeof(png_bytep) * out_h);
		if (!full_rgb || !row_ptrs) {
			logger.error("image-dec", "libpng interlace out of memory");
			free(row_ptrs);
			free(full_rgb);
			free(bgr_image);
			png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
			return NULL;
		}
		for (png_uint_32 y = 0; y < out_h; y++) {
			row_ptrs[y] = full_rgb + y * rowbytes;
		}
		png_read_image(png_ptr, row_ptrs);
		for (png_uint_32 y = 0; y < out_h; y++) {
			rgb888_row_to_rgb565(row_ptrs[y], out_rows + (size_t)y * out_w, (int)out_w);
		}
		free(row_ptrs);
		free(full_rgb);
		row_ptrs = NULL;
		full_rgb = NULL;
	}

	png_read_end(png_ptr, NULL);
	png_destroy_read_struct(&png_ptr, &info_ptr, NULL);

	*width = (int)out_w;
	*height = (int)out_h;
	return bgr_image;
}

} // namespace

// returns in BGR565 format, should be freed
u8 *Image_decode(u8 *input, size_t input_len, int *width, int *height) {
	if (!input || input_len < 4 || !width || !height) {
		return NULL;
	}
	if (input[0] == 0xFF && input[1] == 0xD8) {
		return decode_jpeg(input, input_len, width, height);
	}
	if (input_len >= 8 && png_sig_cmp(input, 0, 8) == 0) {
		return decode_png(input, input_len, width, height);
	}
	logger.error("image-dec", "unsupported image format");
	return NULL;
}
