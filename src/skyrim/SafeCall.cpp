#include "SafeCall.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

namespace thane
{
	namespace
	{
		int Filter(unsigned long a_code) noexcept
		{
			switch (a_code) {
			case EXCEPTION_ACCESS_VIOLATION:
			case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
			case EXCEPTION_DATATYPE_MISALIGNMENT:
			case EXCEPTION_INT_DIVIDE_BY_ZERO:
			case EXCEPTION_IN_PAGE_ERROR:
				return EXCEPTION_EXECUTE_HANDLER;
			default:
				return EXCEPTION_CONTINUE_SEARCH;
			}
		}
	}

	bool SafeCall(SectionFn a_fn, void* a_ctx)
	{
		__try {
			a_fn(a_ctx);
			return true;
		} __except (Filter(GetExceptionCode())) {
			return false;
		}
	}
}
