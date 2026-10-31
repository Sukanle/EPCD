#ifndef SKL_EPCD_CONFIG_H
#define SKL_EPCD_CONFIG_H

#  ifndef SKL_DELETE_COPYABLE
#    define SKL_DELETE_COPYABLE(CLASS)          \
        CLASS(const CLASS &) noexcept = delete; \
        CLASS &operator=(const CLASS &) noexcept = delete;
#  endif

#  ifndef SKL_DELETE_MOVEABLE
#    define SKL_DELETE_MOVEABLE(CLASS)     \
        CLASS(CLASS &&) noexcept = delete; \
        CLASS &operator=(CLASS &&) noexcept = delete;
#  endif

#  ifndef SKL_DEFAULT_COPYABLE
#    define SKL_DEFAULT_COPYABLE(CLASS)          \
        CLASS(const CLASS &) noexcept = default; \
        CLASS &operator=(const CLASS &) noexcept = default;
#  endif

#  ifndef SKL_DEFAULT_MOVEABLE
#    define SKL_DEFAULT_MOVEABLE(CLASS)     \
        CLASS(CLASS &&) noexcept = default; \
        CLASS &operator=(CLASS &&) noexcept = default;
#  endif

#  ifndef SKL_DEFAULT_COPYMOVE
#    define SKL_DEFAULT_COPYMOVE(CLASS) \
        SKL_DEFAULT_COPYABLE(CLASS)     \
        SKL_DEFAULT_MOVEABLE(CLASS)
#  endif

#  ifndef SKL_DELETE_COPYMOVE
#    define SKL_DELETE_COPYMOVE(CLASS) \
        SKL_DELETE_COPYABLE(CLASS)     \
        SKL_DELETE_MOVEABLE(CLASS)
#  endif
#endif
