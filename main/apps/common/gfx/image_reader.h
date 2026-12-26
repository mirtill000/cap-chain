/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <assets/gfx_image.h>
#include <cstddef>
#include <cstdint>

namespace gfx {

// Reads the pixels of a generated image from the first to the last, as they are stored: RGB565 with swapped bytes.
class ImageReader {
public:
    explicit ImageReader(const gfx_image_dsc_t& image)
        : _image(image), _data(static_cast<const std::uint8_t*>(image.data)), _end(_data + image.data_size)
    {
    }

    // False when the image has no more pixels.
    bool read(std::uint16_t* pixels, std::size_t count)
    {
        if (_image.format == GFX_IMAGE_FORMAT_RGB565_SWAPPED) {
            for (std::size_t index = 0; index < count; ++index) {
                if (_end - _data < 2) {
                    return false;
                }
                pixels[index] = static_cast<std::uint16_t>(_data[0] | _data[1] << 8U);
                _data += 2;
            }
            return true;
        }
        for (std::size_t index = 0; index < count; ++index) {
            if (_left == 0 && !nextRun()) {
                return false;
            }
            if (!_repeated) {
                if (_data == _end) {
                    return false;
                }
                _color = _image.palette[*_data++];
            }
            pixels[index] = _color;
            --_left;
        }
        return true;
    }

private:
    bool nextRun()
    {
        if (_end - _data < 2) {
            return false;
        }
        const std::uint8_t count = *_data++;
        _repeated                = count >= 128;
        _left                    = _repeated ? count - 126 : count + 1;
        if (_repeated) {
            _color = _image.palette[*_data++];
        }
        return true;
    }

    const gfx_image_dsc_t& _image;
    const std::uint8_t* _data;
    const std::uint8_t* _end;
    int _left            = 0;
    bool _repeated       = false;
    std::uint16_t _color = 0;
};

}  // namespace gfx
