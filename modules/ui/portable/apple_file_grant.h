#pragma once
#import <Foundation/Foundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <ladybyte/ui/file_selection.h>
#include <cstring>

namespace ladybyte::ui::portable_detail {
  inline NSArray<UTType*>* fileContentTypes(const std::string& accept) {
    NSMutableArray<UTType*>* values=[NSMutableArray array];
    NSString* filter=[[NSString alloc] initWithBytes:accept.data() length:accept.size() encoding:NSUTF8StringEncoding];
    for(NSString* raw in [filter componentsSeparatedByString:@","]){
      NSString* token=[raw stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
      if(!token.length) continue;
      UTType* type=nil;
      if([token hasPrefix:@"."]&&token.length>1) type=[UTType typeWithFilenameExtension:[token substringFromIndex:1]];
      else if([token isEqualToString:@"image/*"]) type=UTTypeImage;
      else if([token isEqualToString:@"audio/*"]) type=UTTypeAudio;
      else if([token isEqualToString:@"video/*"]) type=UTTypeMovie;
      else type=[UTType typeWithMIMEType:token];
      if(!type)return @[UTTypeData];
      [values addObject:type];
    }
    return values.count?values:@[UTTypeData];
  }
  struct AppleFileGrant {
    NSURL* url;
    NSFileHandle* handle;
    bool securityScope;
    ~AppleFileGrant() {
      if(handle)[handle closeAndReturnError:nullptr];
      if(securityScope)[url stopAccessingSecurityScopedResource];
    }
  };
  inline FileSelectionResult acquireFileURLs(NSArray<NSURL*>* urls) {
    SelectedFiles files;
    try {
      for(NSURL* url in urls){
        if(!url.isFileURL)return std::unexpected("Unsupported document provider grant");
        auto grant=std::make_shared<AppleFileGrant>();
        grant->url=url;
        grant->securityScope=[url startAccessingSecurityScopedResource];
        NSNumber* regular=nil; NSNumber* size=nil; UTType* type=nil;
        if(![url getResourceValue:&regular forKey:NSURLIsRegularFileKey error:nullptr]||!regular.boolValue)
          return std::unexpected("The selected item is not a regular file");
        [url getResourceValue:&size forKey:NSURLFileSizeKey error:nullptr];
        [url getResourceValue:&type forKey:NSURLContentTypeKey error:nullptr];
        // Coordinate access to Files/iCloud document provider URLs. Keep the
        // open file descriptor and security scope alive, not an exposed path.
        NSFileCoordinator* coordinator=[[NSFileCoordinator alloc] initWithFilePresenter:nil];
        NSError* error=nil;
        [coordinator coordinateReadingItemAtURL:url options:0 error:&error byAccessor:^(NSURL* coordinated){
          grant->handle=[NSFileHandle fileHandleForReadingFromURL:coordinated error:nullptr];
        }];
        if(error||!grant->handle)return std::unexpected("Unable to acquire the selected document");
        const char* name=url.lastPathComponent.UTF8String;
        const char* mime=type.preferredMIMEType.UTF8String;
        files.emplace_back(SelectedFile::Metadata{name?name:"", mime?mime:"",
          size?std::optional<std::uint64_t>(size.unsignedLongLongValue):std::nullopt},
          [grant](std::uint64_t offset,std::size_t count,SelectedFile::Completion done){
            NSError* error=nil;
            if(![grant->handle seekToOffset:offset error:&error]){done(std::unexpected("Unable to seek selected file"));return;}
            NSData* data=[grant->handle readDataUpToLength:count error:&error];
            if(error){done(std::unexpected("Unable to read selected file"));return;}
            SelectedFile::Bytes bytes(data.length);
            if(data.length)std::memcpy(bytes.data(),data.bytes,data.length);
            done(std::move(bytes));
          });
      }
    } catch(const std::exception&) { return std::unexpected("Unable to acquire selected document"); }
    return std::optional<SelectedFiles>{std::move(files)};
  }
}
