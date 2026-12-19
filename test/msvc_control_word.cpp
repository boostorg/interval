/* Boost test/msvc_control_word.cpp
 * The MSVC backend keeps x87 control words and translates them to and from
 * _control87 values. Checks every field both ways.
 *
 * Copyright 2026 Sayan Samanta
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE_1_0.txt or
 * copy at http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/numeric/interval.hpp>
#include <boost/core/lightweight_test.hpp>

// Only x86 and x64 MSVC use this backend.
#ifdef BOOST_NUMERIC_INTERVAL_DETAIL_MSVC_ROUNDING_CONTROL_HPP

typedef boost::numeric::interval_lib::detail::x86_rounding backend;

struct field
{
  unsigned short hard; // bits in the x87 control word
  unsigned int msvc;   // the _control87 value they stand for
  unsigned int mask;   // the _control87 field that value lives in
};

static const field fields[] = {
  { 0x0001, _EM_INVALID,    _EM_INVALID    },
  { 0x0002, _EM_DENORMAL,   _EM_DENORMAL   },
  { 0x0004, _EM_ZERODIVIDE, _EM_ZERODIVIDE },
  { 0x0008, _EM_OVERFLOW,   _EM_OVERFLOW   },
  { 0x0010, _EM_UNDERFLOW,  _EM_UNDERFLOW  },
  { 0x0020, _EM_INEXACT,    _EM_INEXACT    },
  { 0x0000, _PC_24,         _MCW_PC        },
  { 0x0200, _PC_53,         _MCW_PC        },
  { 0x0300, _PC_64,         _MCW_PC        },
  { 0x0000, _RC_NEAR,       _MCW_RC        },
  { 0x0400, _RC_DOWN,       _MCW_RC        },
  { 0x0800, _RC_UP,         _MCW_RC        },
  { 0x0c00, _RC_CHOP,       _MCW_RC        },
  { 0x1000, _IC_AFFINE,     _MCW_IC        }
};

int main()
{
  for (unsigned int i = 0; i != sizeof(fields) / sizeof(fields[0]); ++i)
    BOOST_TEST_EQ(backend::hard2msvc(fields[i].hard) & fields[i].mask, fields[i].msvc);

  static const unsigned int pc[] = { 0x0000, 0x0200, 0x0300 };
  for (unsigned int em = 0; em != 0x40; ++em)
    for (unsigned int p = 0; p != 3; ++p)
      for (unsigned int rc = 0; rc != 0x1000; rc += 0x400)
        for (unsigned int ic = 0; ic != 0x2000; ic += 0x1000) {
          const unsigned short cw = static_cast<unsigned short>(em | pc[p] | rc | ic);
          BOOST_TEST_EQ(backend::msvc2hard(backend::hard2msvc(cw)), cw);
        }

  return boost::report_errors();
}

#else

int main()
{
  return boost::report_errors();
}

#endif
