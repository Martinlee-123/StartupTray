"""Build and verify the per-user MSI with Windows Installer, makecab and Python 3."""
from pathlib import Path
import ctypes as c, sys, uuid, subprocess, tempfile, hashlib

msi=c.WinDLL("msi")
u=c.c_uint32
def check(rc,where):
    if rc: raise RuntimeError(f'{where}: MSI error {rc}')
def close(h):
    if h: msi.MsiCloseHandle(h)
def open_db(path,mode):
    h=u()
    check(msi.MsiOpenDatabaseW(str(path),c.c_void_p(mode),c.byref(h)),'open')
    return h
def sql(db,query,values=(),read=False):
    view=u()
    query=query.replace('@',chr(96))
    check(msi.MsiDatabaseOpenViewW(db,query,c.byref(view)),query)
    rec=msi.MsiCreateRecord(len(values)) if values else 0
    try:
        for i,v in enumerate(values,1):
            if v is None: continue
            if isinstance(v,int): rc=msi.MsiRecordSetInteger(rec,i,v)
            elif isinstance(v,Path): rc=msi.MsiRecordSetStreamW(rec,i,str(v))
            else: rc=msi.MsiRecordSetStringW(rec,i,v)
            check(rc,str(v))
        check(msi.MsiViewExecute(view,rec),query+' '+str(values))
        if read:
            out=[]
            while True:
                row=u()
                rc=msi.MsiViewFetch(view,c.byref(row))
                if rc==259: break
                check(rc,'fetch')
                try:
                    if read=='stream':
                        buf=c.create_string_buffer(65536)
                        chunks=[]
                        while True:
                            size=u(len(buf))
                            check(msi.MsiRecordReadStream(row,1,buf,c.byref(size)),'read cabinet')
                            if not size.value: break
                            chunks.append(buf.raw[:size.value])
                        out.append(b''.join(chunks))
                    else:
                        fields=[]
                        for idx in range(1,msi.MsiRecordGetFieldCount(row)+1):
                            buf=c.create_unicode_buffer(4096)
                            size=u(4096)
                            check(msi.MsiRecordGetStringW(row,idx,buf,c.byref(size)),'read field')
                            fields.append(buf.value)
                        out.append(tuple(fields))
                finally: close(row)
            return out
    finally:
        close(rec)
        msi.MsiViewClose(view)
        close(view)
def author(dest,src,tmp):
    if dest.exists(): raise FileExistsError(dest)
    files=[('AppExe','STTRAY.EXE|StartupTray.exe','0.9.11.10'),('HelpPage','START.HTM|Start.html',None)]
    ddf=tmp/'cab.ddf'
    ddf.write_text('\n'.join(['.OPTION EXPLICIT','.Set Cabinet=on','.Set Compress=on',
        '.Set CompressionType=MSZIP','.Set CabinetNameTemplate=payload.cab','.Set DiskDirectoryTemplate=.',
        '.Set MaxDiskSize=0','.Set FolderSizeThreshold=0']+
        [f'"{f.split("|")[1]}" {key}' for key,f,_ in files]),encoding='ascii')
    for _,f,_ in files:
        fn=f.split('|')[1]
        (tmp/fn).write_bytes((src/fn).read_bytes())
    subprocess.run(['makecab.exe','/F',ddf.name],cwd=tmp,check=True,stdout=subprocess.DEVNULL)
    db=open_db(dest,3)
    def table(name,definition,keys,rows):
        fields=[part.split()[0] for part in definition.split(',')]
        body=', '.join('@'+part.split()[0]+'@ '+part.split(' ',1)[1] for part in definition.split(','))
        pk=', '.join('@'+k+'@' for k in keys.split())
        sql(db,'CREATE TABLE @'+name+'@ ('+body+' PRIMARY KEY '+pk+')')
        cols=', '.join('@'+k+'@' for k in fields)
        insert='INSERT INTO @'+name+'@ ('+cols+') VALUES ('+', '.join('?' for _ in fields)+')'
        for row in rows:
            assert len(fields)==len(row), (name,row)
            sql(db,insert,row)
    try:
        summary=u()
        check(msi.MsiGetSummaryInformationW(db,None,12,c.byref(summary)),'summary')
        for pid,val in [(1,1252),(2,'Installation Database'),(3,'StartupTray 0.9.11 Beta 10'),
                        (4,'StartupTray'),(7,'x64;1033'),(9,'{'+str(uuid.uuid4()).upper()+'}'),(14,500),
                        (15,10),(18,'StartupTray Packaging'),(19,2)]:
            kind=30 if isinstance(val,str) else (2 if pid==1 else 3)
            check(msi.MsiSummaryInfoSetPropertyW(summary,pid,kind,val if kind!=30 else 0,None,
                                                val if kind==30 else None),'summary '+str(pid))
        check(msi.MsiSummaryInfoPersist(summary),'persist summary')
        close(summary)
        table('Property','Property CHAR(72) NOT NULL,Value CHAR(0) NOT NULL LOCALIZABLE','Property',[
            ('ProductCode','{2B8D419B-62AB-44C4-8C45-DAE99BF03AC2}'),
            ('UpgradeCode','{9A58499E-C86F-4BF7-953B-632708E9421B}'),
            ('ProductName','StartupTray 0.9.11 Beta 10 (x64)'),('Manufacturer','StartupTray'),
            ('ProductLanguage','1033'),('ProductVersion','0.9.11'),('INSTALLLEVEL','1'),
            ('SecureCustomProperties','ST_OLDER;ST_NEWER'),
            ('ARPNOMODIFY','1'),('MSIRESTARTMANAGERCONTROL','Disable'),('REBOOT','ReallySuppress')])
        # Use the three-field MSI version. Detect newer versions without removing them.
        upgrade='{9A58499E-C86F-4BF7-953B-632708E9421B}'
        table('Upgrade','UpgradeCode CHAR(38) NOT NULL,VersionMin CHAR(20),VersionMax CHAR(20),Language CHAR(255),Attributes SHORT NOT NULL,Remove CHAR(255),ActionProperty CHAR(72) NOT NULL','UpgradeCode VersionMin VersionMax Language Attributes',[
            (upgrade,None,'0.9.11',None,0,None,'ST_OLDER'),
            (upgrade,'0.9.11',None,None,258,None,'ST_NEWER')])
        table('LaunchCondition','Condition CHAR(255) NOT NULL,Description CHAR(255) NOT NULL LOCALIZABLE','Condition',[
            ('Installed OR NOT ST_NEWER','A newer or equal version is installed. Exit Setup.'),
            ('Installed OR (VersionNT64 AND NOT ALLUSERS)','Install for the current user on Windows x64.')])
        table('Directory','Directory CHAR(72) NOT NULL,Directory_Parent CHAR(72),DefaultDir CHAR(255) NOT NULL LOCALIZABLE','Directory',[
            ('TARGETDIR',None,'SourceDir'),('LocalAppDataFolder','TARGETDIR','.'),
            ('ProgramsDir','LocalAppDataFolder','Programs'),('INSTALLDIR','ProgramsDir','STTRAY|StartupTray'),
            ('ProgramMenuFolder','TARGETDIR','.')])
        table('Component','Component CHAR(72) NOT NULL,ComponentId CHAR(38),Directory_ CHAR(72) NOT NULL,Attributes SHORT NOT NULL,Condition CHAR(255),KeyPath CHAR(72)','Component',[
            ('App','{97BCD052-8C37-494B-A501-45BA938FD6F4}','INSTALLDIR',260,None,'UserInstall')])
        table('Registry','Registry CHAR(72) NOT NULL,Root SHORT NOT NULL,Key CHAR(255) NOT NULL LOCALIZABLE,Name CHAR(255) LOCALIZABLE,Value CHAR(0) LOCALIZABLE,Component_ CHAR(72) NOT NULL','Registry',[
            ('UserInstall',1,r'Software\StartupTray\Installer','Location','[INSTALLDIR]','App')])
        table('Feature','Feature CHAR(38) NOT NULL,Feature_Parent CHAR(38),Title CHAR(64) LOCALIZABLE,Description CHAR(255) LOCALIZABLE,Display SHORT,Level SHORT NOT NULL,Directory_ CHAR(72),Attributes SHORT NOT NULL','Feature',[
            ('Main',None,'StartupTray','StartupTray and offline help',1,1,'INSTALLDIR',8)])
        table('FeatureComponents','Feature_ CHAR(38) NOT NULL,Component_ CHAR(72) NOT NULL','Feature_ Component_',[('Main','App')])
        table('File','File CHAR(72) NOT NULL,Component_ CHAR(72) NOT NULL,FileName CHAR(255) NOT NULL LOCALIZABLE,FileSize LONG NOT NULL,Version CHAR(72),Language CHAR(20),Attributes SHORT,Sequence SHORT NOT NULL','File',[
            (key,'App',name,(src/name.split('|')[1]).stat().st_size,ver,None,512,i)
            for i,(key,name,ver) in enumerate(files,1)])
        table('Media','DiskId SHORT NOT NULL,LastSequence SHORT NOT NULL,DiskPrompt CHAR(64) LOCALIZABLE,Cabinet CHAR(255),VolumeLabel CHAR(32),Source CHAR(72)','DiskId',[
            (1,len(files),None,'#payload.cab',None,None)])
        sql(db,'INSERT INTO @_Streams@ (@Name@, @Data@) VALUES (?, ?)',('payload.cab',tmp/'payload.cab'))
        table('Shortcut','Shortcut CHAR(72) NOT NULL,Directory_ CHAR(72) NOT NULL,Name CHAR(128) NOT NULL LOCALIZABLE,Component_ CHAR(72) NOT NULL,Target CHAR(72) NOT NULL,Arguments CHAR(255),Description CHAR(255) LOCALIZABLE,Hotkey SHORT,Icon_ CHAR(72),IconIndex SHORT,ShowCmd SHORT,WkDir CHAR(72)','Shortcut',[
            ('OpenApp','ProgramMenuFolder','STTRAY|StartupTray','App','[#AppExe]',None,'Open StartupTray',None,None,None,1,'INSTALLDIR')])
        table('RemoveFile','FileKey CHAR(72) NOT NULL,Component_ CHAR(72) NOT NULL,FileName CHAR(255) LOCALIZABLE,DirProperty CHAR(72) NOT NULL,InstallMode SHORT NOT NULL','FileKey',[
            ('RemoveAppDir','App',None,'INSTALLDIR',2)])
        seq='Action CHAR(72) NOT NULL,Condition CHAR(255),Sequence SHORT'
        base=[('FindRelatedProducts','NOT Installed',50),('LaunchConditions',None,100),('CostInitialize',None,800),('FileCost',None,900),('CostFinalize',None,1000)]
        table('InstallUISequence',seq,'Action',base+[('ExecuteAction',None,1300)])
        table('InstallExecuteSequence',seq,'Action',base+[('RemoveExistingProducts','ST_OLDER AND NOT Installed',1510)]+[(s,None,n) for n,s in [
            (1200,'InstallValidate'),(1500,'InstallInitialize'),(1600,'ProcessComponents'),
            (1800,'UnpublishFeatures'),(2600,'RemoveRegistryValues'),(3200,'RemoveShortcuts'),
            (3500,'RemoveFiles'),(3600,'RemoveFolders'),(3700,'CreateFolders'),(4000,'InstallFiles'),
            (4500,'CreateShortcuts'),(5000,'WriteRegistryValues'),(6000,'RegisterUser'),
            (6100,'RegisterProduct'),(6300,'PublishFeatures'),(6400,'PublishProduct'),(6600,'InstallFinalize')]])
        table('AdminUISequence',seq,'Action',base[2:]+[('ExecuteAction',None,1300)])
        table('AdminExecuteSequence',seq,'Action',base[2:]+[(s,None,n) for n,s in [
            (1200,'InstallValidate'),(1500,'InstallInitialize'),(3900,'InstallAdminPackage'),
            (4000,'InstallFiles'),(6600,'InstallFinalize')]])
        check(msi.MsiDatabaseCommit(db),'commit')
    finally: close(db)
def verify(dest,src,tmp):
    db=open_db(dest,0)
    try:
        rows=lambda q:sql(db,q,read=True)
        assert rows("SELECT @Name@ FROM @_Tables@ WHERE @Name@='CustomAction'")==[]
        assert rows('SELECT @Root@, @Key@ FROM @Registry@')==[('1',r'Software\StartupTray\Installer')]
        assert rows('SELECT @Directory_@, @Target@ FROM @Shortcut@')==[('ProgramMenuFolder','[#AppExe]')]
        assert rows('SELECT @FileName@ FROM @RemoveFile@')==[('',)]
        props=dict(rows('SELECT @Property@, @Value@ FROM @Property@'))
        assert 'ALLUSERS' not in props and props['ProductVersion']=='0.9.11'
        assert props['SecureCustomProperties']=='ST_OLDER;ST_NEWER'
        assert set(rows('SELECT @UpgradeCode@, @VersionMin@, @VersionMax@, @Attributes@, @ActionProperty@ FROM @Upgrade@'))=={
            (props['UpgradeCode'],'','0.9.11','0','ST_OLDER'),(props['UpgradeCode'],'0.9.11','','258','ST_NEWER')}
        schedule={a:(b,int(c)) for a,b,c in rows('SELECT @Action@, @Condition@, @Sequence@ FROM @InstallExecuteSequence@')}
        assert schedule['FindRelatedProducts'][1]<schedule['LaunchConditions'][1]
        assert schedule['InstallInitialize'][1]<schedule['RemoveExistingProducts'][1]<schedule['ProcessComponents'][1]
        assert schedule['RemoveExistingProducts'][0]=='ST_OLDER AND NOT Installed'
        assert ('Installed OR NOT ST_NEWER',) in rows('SELECT @Condition@ FROM @LaunchCondition@')
        print('PASS older product detection, transactional upgrade order and downgrade guard')
        steps={x[0] for x in rows('SELECT @Action@ FROM @InstallExecuteSequence@')}
        assert {'RemoveFiles','RemoveShortcuts','RemoveRegistryValues','InstallFiles','InstallFinalize'}<=steps
        blob,=sql(db,"SELECT @Data@ FROM @_Streams@ WHERE @Name@='payload.cab'",read='stream')
        (tmp/'test.cab').write_bytes(blob)
        names=rows('SELECT @File@, @FileName@ FROM @File@')
        assert len(names)==2
    finally: close(db)
    extract=tmp/'check'
    extract.mkdir()
    subprocess.run(['expand.exe','test.cab','-F:*','check'],cwd=tmp,check=True,stdout=subprocess.DEVNULL)
    for key,filename in names:
        original=(src/filename.split('|')[1]).read_bytes()
        assert original==(extract/key).read_bytes()
        print('PASS MSI',key,len(original),hashlib.sha256(original).hexdigest())
    print('PASS current-user only, Start menu, removal actions, no custom action or autorun')
def check_cost(dest):
    # Open an evaluation session, ignore installed state. Do not execute installation.
    msi.MsiSetInternalUI(2,None)
    h=u()
    check(msi.MsiOpenPackageExW(str(dest),1,c.byref(h)),'query package')
    try:
        for action in ('FindRelatedProducts','LaunchConditions','CostInitialize','FileCost','CostFinalize'):
            check(msi.MsiDoActionW(h,action),action)
        buf=c.create_unicode_buffer(4096)
        n=u(len(buf))
        check(msi.MsiGetTargetPathW(h,'INSTALLDIR',buf,c.byref(n)),'query install path')
        assert Path(buf.value).parts[-2:]==('Programs','StartupTray')
        print('PASS launch conditions and costing, Programs/StartupTray, no installation performed')
    finally: close(h)
if __name__=='__main__':
    if not __debug__: raise RuntimeError('Run without -O')
    src=Path(sys.argv[1]).resolve(strict=True)
    dest=Path(sys.argv[2]).resolve()
    with tempfile.TemporaryDirectory(dir=dest.parent) as folder:
        tmp=Path(folder)
        if '--verify' not in sys.argv:
            author(dest,src,tmp)
        verify(dest,src,tmp)
        if "--cost" in sys.argv: check_cost(dest)
