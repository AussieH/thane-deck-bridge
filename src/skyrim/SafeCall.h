#pragma once

namespace thane
{
	using SectionFn = void (*)(void*);

	bool SafeCall(SectionFn a_fn, void* a_ctx);
}
