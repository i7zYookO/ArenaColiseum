// NSURLSession, for iPhone.
#include "net/Http.h"
#import <Foundation/Foundation.h>

@interface ArenaHttp : NSObject <NSURLSessionDataDelegate> {
@public
    const std::function<bool(const char*, size_t)>* data;
    dispatch_semaphore_t done;
    int status;
}
@end
@implementation ArenaHttp
- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveResponse:(NSURLResponse*)response completionHandler:(void (^)(NSURLSessionResponseDisposition))next {
    status = static_cast<int>([(NSHTTPURLResponse*)response statusCode]);
    next(status == 200 ? NSURLSessionResponseAllow : NSURLSessionResponseCancel);
}
- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveData:(NSData*)piece {
    if (!(*data)(static_cast<const char*>(piece.bytes), piece.length)) [task cancel];
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error { dispatch_semaphore_signal(done); }
@end

namespace ac::net {
int HttpRequest(const std::string& url, const std::string* body, int silence, const std::function<bool(const char*, size_t)>& data) {
    @autoreleasepool {
        ArenaHttp* call = [ArenaHttp new]; call->data = &data; call->done = dispatch_semaphore_create(0); call->status = 0;
        NSMutableURLRequest* request = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:[NSString stringWithUTF8String:url.c_str()]] cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:silence];
        [request setValue:@"ArenaColiseum" forHTTPHeaderField:@"User-Agent"];
        if (body) { request.HTTPMethod = @"POST"; request.HTTPBody = [NSData dataWithBytes:body->data() length:body->size()]; }
        NSURLSession* session = [NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration ephemeralSessionConfiguration] delegate:call delegateQueue:nil];
        [[session dataTaskWithRequest:request] resume];
        dispatch_semaphore_wait(call->done, DISPATCH_TIME_FOREVER);
        [session finishTasksAndInvalidate];
        return call->status;
    }
}
}  // namespace ac::net
