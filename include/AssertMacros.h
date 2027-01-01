#pragma once
#ifndef check
#define check(assertion) do { (void)(assertion); } while (0)
#endif
#ifndef require
#define require(assertion, exceptionLabel) do { if (!(assertion)) goto exceptionLabel; } while (0)
#endif
#ifndef require_noerr
#define require_noerr(errorCode, exceptionLabel) do { if ((errorCode) != 0) goto exceptionLabel; } while (0)
#endif
#ifndef __Require
#define __Require(assertion, exceptionLabel) require(assertion, exceptionLabel)
#endif
#ifndef __Require_noErr
#define __Require_noErr(errorCode, exceptionLabel) require_noerr(errorCode, exceptionLabel)
#endif
