#include <ladybyte/image/image_error.h>

namespace ladybyte::image {
	std::string_view to_string(ImageError error) noexcept {
		switch (error) {
			case ImageError::None:
				return "None";
			case ImageError::InvalidArgument:
				return "InvalidArgument";
			case ImageError::InvalidImage:
				return "InvalidImage";
			case ImageError::InvalidDimensions:
				return "InvalidDimensions";
			case ImageError::InvalidPixelFormat:
				return "InvalidPixelFormat";
			case ImageError::InvalidChannelModel:
				return "InvalidChannelModel";
			case ImageError::InvalidColorSpace:
				return "InvalidColorSpace";
			case ImageError::InvalidAlphaMode:
				return "InvalidAlphaMode";
			case ImageError::InvalidStride:
				return "InvalidStride";
			case ImageError::InvalidBufferSize:
				return "InvalidBufferSize";
			case ImageError::InvalidRegion:
				return "InvalidRegion";
			case ImageError::UnknownFormat:
				return "UnknownFormat";
			case ImageError::UnsupportedFormat:
				return "UnsupportedFormat";
			case ImageError::UnsupportedPixelFormat:
				return "UnsupportedPixelFormat";
			case ImageError::UnsupportedOperation:
				return "UnsupportedOperation";
			case ImageError::UnsupportedOption:
				return "UnsupportedOption";
			case ImageError::EmptyInput:
				return "EmptyInput";
			case ImageError::InputTooLarge:
				return "InputTooLarge";
			case ImageError::DimensionLimitExceeded:
				return "DimensionLimitExceeded";
			case ImageError::MemoryLimitExceeded:
				return "MemoryLimitExceeded";
			case ImageError::IntegerOverflow:
				return "IntegerOverflow";
			case ImageError::DecodeFailed:
				return "DecodeFailed";
			case ImageError::EncodeFailed:
				return "EncodeFailed";
			case ImageError::CorruptedData:
				return "CorruptedData";
			case ImageError::OutOfMemory:
				return "OutOfMemory";
			case ImageError::FileReadFailed:
				return "FileReadFailed";
			case ImageError::FileWriteFailed:
				return "FileWriteFailed";
			case ImageError::StreamError:
				return "StreamError";
			case ImageError::InternalError:
				return "InternalError";
		}
		return "Unknown image error";
	}
}  // namespace ladybyte::image
