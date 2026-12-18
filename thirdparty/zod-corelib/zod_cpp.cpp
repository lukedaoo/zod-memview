#ifdef ZOD_MEM_KEYWORD_OVERRIDE
#define ZOD_MEM_KEYWORD_OVERRIDE_DEFINE
#endif
#include "zod.hpp"

namespace zod {
namespace mem {

Heap<> SystemHeap(&::zod_mem_default_policy);

zod_mem_allocator SystemHeapAllocator::c_type() ZOD_NOEXCEPT {
    return ::zod_mem_default_policy_get()->allocator;
}

namespace internal_base {

void *MemPolicy::alloc(const u32 size, const char *file, const int line) ZOD_NOEXCEPT {
    return ::zod_mem_alloc_at(this->m_policy, size, this->m_tag, file, line);
}

void *MemPolicy::alloc_aligned(const u32 size, const u32 align, const char *file,
                               const int line) ZOD_NOEXCEPT {
    return ::zod_mem_alloc_aligned_at(this->m_policy, size, align, this->m_tag, file, line);
}

void *MemPolicy::realloc(void *ptr, const u32 old_size, const u32 new_size, const char *file,
                         const int line) ZOD_NOEXCEPT {
    return ::zod_mem_realloc_at(this->m_policy, ptr, old_size, new_size, this->m_tag, file, line);
}

void MemPolicy::free(void *ptr, const char *file, const int line) ZOD_NOEXCEPT {
    ::zod_mem_free_at(this->m_policy, ptr, file, line);
}

void MemPolicy::free_sized(void *ptr, const u32 size, const char *file,
                           const int line) ZOD_NOEXCEPT {
    ::zod_mem_free_sized_at(this->m_policy, ptr, size, file, line);
}

}

namespace internal_base {

AreaBase::AreaBase(const u32 capacity, const zod_mem_tag tag) ZOD_NOEXCEPT
    : m_area(::zod_mem_area_create_with_tag(capacity, tag)),
      m_tag(tag) {}

AreaBase::~AreaBase() ZOD_NOEXCEPT { ::zod_mem_area_destroy(this->m_area); }

AreaBase::AreaBase(AreaBase &&other) ZOD_NOEXCEPT : m_area(other.m_area), m_tag(other.m_tag) {
    other.m_area = nullptr;
}

AreaBase &AreaBase::operator=(AreaBase &&other) ZOD_NOEXCEPT {
    if (this == &other) {
        return *this;
    }

    ::zod_mem_area_destroy(this->m_area);
    this->m_area = other.m_area;
    this->m_tag  = other.m_tag;
    other.m_area = nullptr;

    return *this;
}

void *AreaBase::alloc(const u32 size, const char *file, const int line) ZOD_NOEXCEPT {
    strict_assert(this->m_area);

    return ::zod_mem_alloc_at(&this->m_area->policy, size, this->m_tag, file, line);
}

void *AreaBase::alloc_aligned(const u32 size, const u32 align, const char *file,
                              const int line) ZOD_NOEXCEPT {
    strict_assert(this->m_area);

    return ::zod_mem_alloc_aligned_at(&this->m_area->policy, size, align, this->m_tag, file, line);
}

void *AreaBase::realloc(void *ptr, const u32 old_size, const u32 new_size, const char *file,
                        const int line) ZOD_NOEXCEPT {
    strict_assert(this->m_area);

    return ::zod_mem_realloc_at(&this->m_area->policy, ptr, old_size, new_size, this->m_tag, file,
                                line);
}

void AreaBase::reset() ZOD_NOEXCEPT { ::zod_mem_area_reset(this->m_area); }

}

}
}
