import {world,restore,serialize} from './engine.mjs';

// Only the two DEPET keys are read. The v1 key is read-only for rollback.
export const KEY='depet.rhythm.1', LEGACY='depet.genesis.v1';
export function openVault(getStorage){
  let store, last=null, warning='',active=world(42,12);
  try{
    store=getStorage();
    const saved=store.getItem(KEY);
    const raw=saved??store.getItem(LEGACY);
    if(raw!==null)active=restore(raw);
    last=saved;
  }catch{
    warning='Temporary session. Storage is unavailable or the save is invalid. Original left intact.';
  }
  function persist(w){
    if(warning)return false;
    try{
      if(store.getItem(KEY)!==last){
        warning='Another tab changed the save. Export this session before reloading.';
        return false;
      }
      const data=serialize(w);
      store.setItem(KEY,data);
      last=data;
      return true;
    }catch{
      warning='Storage full or blocked. Export this session to keep it.';
      return false;
    }
  }
  // Retain the previous snapshot under its own key before owner-confirmed restore.
  function replace(raw,previous){
    const next=restore(raw);
    if(warning)throw Error('Saving is unavailable. Original left intact.');
    if(store.getItem(KEY)!==last)throw Error('Save changed in another tab. Reload first.');
    let i=0;
    while(i<100&&store.getItem(KEY+'.backup.'+i)!==null)i++;
    if(i===100)throw Error('Backup limit reached. Original left intact.');
    const key=KEY+'.backup.'+i;
    store.setItem(key,serialize(previous));
    if(!persist(next))throw Error(warning);
    return {next,key};
  }
  return {initial:active,persist,replace,get warning(){return warning;}};
}
