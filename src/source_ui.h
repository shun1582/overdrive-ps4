#pragma once
enum SourceAction {SRC_NONE,SRC_IMPORT,SRC_URL,SRC_REFRESH,SRC_TOGGLE,SRC_REMOVE};
struct SourceUI {
 int page=0,row=0,slot=0,choice=0;
 bool busy=false,ime=false,first=false;
 SourceAction request=SRC_NONE;
 char edit[256]={},message[140]={};
 struct Info {int count=0;bool enabled=false;char address[256]={};} info[4];
};
