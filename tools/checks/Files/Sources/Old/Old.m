#import "Old.h"
NSString *old_word(void) { return [NSString stringWithContentsOfURL:[SWIFTPM_MODULE_BUNDLE URLForResource:@"word" withExtension:@"txt"] encoding:NSUTF8StringEncoding error:nil]; }
