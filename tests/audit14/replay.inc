  // AUDIT13 console navigation. Supply a synthetic decoded pair on a miss.
  // This isolates retention, excluding speculative work, zoom changes and HTTP.
  {
    const int turns[]={7,8,9,10,11,12,13,14,13,12,13,14,15,16,15,16,15,14,15,16,15,14,15,16,15,16,15,16,15,16,15,16,15,16,15,14,15,16,15,14,15,16,15,14,15,16,17,18,17,16,17,18,17,16,17,18,0,1,2,3,2,3,2,3,2,3,2,3};
    Book::CbzState s;
    Book::CbzState::CbzWorker w;
    s.worker=&w;s.archive_path="manga-online:/Online - test.cbz";s.viewport.zoom_index=4;
    int hits=0,returns=0;bool seen[20]={};
    for(int p:turns){
      RetainCbzPrevious(&s,p);
      if(seen[p])++returns;
      if(PromoteCbzAdjacentSlotIfMatching(&s,p)){
        ++hits;assert(s.current_interactive.pixels[0]==p && s.current_preview.pixels[0]==p);
      }else{
        for(auto *c:{&s.current_preview,&s.current_interactive}){
          c->page=p;c->zoom_index=4;c->bitmap_width=c==&s.current_preview?160:540;
          c->bitmap_height=c==&s.current_preview?224:800;
          c->pixels.assign(c->bitmap_width*c->bitmap_height,p);
        }
      }
      seen[p]=true;
    }
    printf("Replay: %d / %d revisits retained at fixed zoom\n",hits,returns);
    assert(hits==returns);
  }
