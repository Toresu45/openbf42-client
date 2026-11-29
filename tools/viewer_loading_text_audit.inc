// SPDX-License-Identifier: GPL-3.0-or-later
static void auditLoadingText(Renderer* r,NSString* prefix){
    auto menu=bf::RetailFrontMenu::load(*r->modelAssets);unsigned notices=0;
    for(int state:{6,2,3}){
        bf::SpawnMenuView view;
        view.numbers["Load/LoadState"]=state==6?6:1;
        view.numbers["Join/ShowFailedToJoin"]=state==6?0:state;
        auto frame=menu.frame(bf::RetailFrontPage::Loading,view);
        const auto count=std::count_if(frame.draws.begin(),frame.draws.end(),[](const auto& d){return d.style=="BfCenterStyle";});
        bf::demand(count>0,"Loading audit did not reach original centered notice");notices+=unsigned(count);
        [r setFrontFrame:frame];
        [r snapshot:[prefix stringByAppendingFormat:@"-%d.png",state] width:1280 height:960];
    }
    r->frontFrame.reset();
    std::cout<<"PASS "<<notices<<" authored loading/connection notices with BfCenterStyle through Metal"<<std::endl;
}
