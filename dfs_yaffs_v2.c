#include <rtthread.h>
#include <rtdevice.h>
#include <dfs_fs.h>
#include <dfs_file.h>
#include <dfs_dentry.h>
#include <dfs_mnt.h>
#include "core/yaffs_guts.h"
#include "direct/yaffsfs.h"

static int dfs_yfile_open(struct dfs_file* file)
{
    int fd;
    int oflag;
    int result;

    oflag = file->flags;
    if (oflag & O_DIRECTORY)
    {
        yaffs_DIR* dir;
        if (oflag & O_CREAT)
        {
            result = yaffs_mkdir_reldev(file->vnode->data, file->dentry->pathname, 0x777);
            if (result < 0)
            {
                return yaffsfs_GetLastError();
            }
        }
        /* open dir */
        dir = yaffs_opendir_reldev(file->vnode->data, file->dentry->pathname);
        if (dir == RT_NULL)
        {
            return yaffsfs_GetLastError();
        }
        /* save this pointer,will used by dfs_yaffs_getdents*/
        file->data = dir;
        return 0;
    }

    /* regular file operations */
    fd = yaffs_open_reldev(file->vnode->data, file->dentry->pathname, oflag, S_IREAD | S_IWRITE);
    if (fd < 0)
    {
        return yaffsfs_GetLastError();
    }

    file->data        = (void*)fd;
    file->fpos        = yaffs_lseek(fd, 0, SEEK_CUR);
    file->vnode->size = yaffs_lseek(fd, 0, SEEK_END);
    yaffs_lseek(fd, file->fpos, SEEK_SET);

    if (oflag & O_APPEND)
    {
        file->fpos        = file->vnode->size;
        file->vnode->size = yaffs_lseek(fd, 0, SEEK_END);
    }

    return 0;
}

static int dfs_yfile_close(struct dfs_file* file)
{
    int oflag;
    int fd;

    oflag = file->flags;
    if (oflag & O_DIRECTORY) /* operations about dir */
    {
        if (yaffs_closedir((yaffs_DIR*)(file->data)) < 0)
        {
            return yaffsfs_GetLastError();
        }
        return 0;
    }

    /* regular file operations */
    fd = (int)(file->data);

    if (yaffs_close(fd) == 0)
    {
        return 0;
    }

    /* release memory */
    return yaffsfs_GetLastError();
}

static int dfs_yfile_ioctl(struct dfs_file* file, int cmd, void* arg)
{
    return -ENOSYS;
}

static ssize_t dfs_yfile_read(struct dfs_file* file, void* buf, size_t count, off_t* pos)
{
    int fd;
    int char_read;

    fd        = (int)(file->data);
    char_read = yaffs_read(fd, buf, count);
    if (char_read < 0)
    {
        return yaffsfs_GetLastError();
    }

    /* update position */
    file->fpos = yaffs_lseek(fd, 0, SEEK_CUR);
    *pos       = file->fpos;

    return char_read;
}

static ssize_t dfs_yfile_write(struct dfs_file* file, const void* buf, size_t count, off_t* pos)
{
    int fd;
    int char_write;

    fd = (int)(file->data);

    char_write = yaffs_write(fd, buf, count);
    if (char_write < 0)
    {
        return yaffsfs_GetLastError();
    }

    /* update position */
    file->fpos = yaffs_lseek(fd, 0, SEEK_CUR);
    *pos       = file->fpos;

    return char_write;
}

static int dfs_yfile_flush(struct dfs_file* file)
{
    int fd;
    int result;

    fd = (int)(file->data);

    result = yaffs_flush(fd);
    if (result < 0)
    {
        return yaffsfs_GetLastError();
    }

    return 0;
}

static off_t dfs_yfile_lseek(struct dfs_file* file, off_t offset, int wherece)
{
    int fd;
    int result;

    fd = (int)(file->data);

    /* set offset as current offset */
    result = yaffs_lseek(fd, offset, wherece);
    if (result < 0)
    {
        return yaffsfs_GetLastError();
    }

    return result;
}

static int dfs_yfile_truncate(struct dfs_file* file, off_t length)
{
    return yaffs_truncate_reldev(file->vnode->data, file->dentry->pathname, length);
}

static int dfs_yfile_getdents(struct dfs_file* file, struct dirent* dirp, uint32_t count)
{
    rt_uint32_t index;
    struct dirent* d;
    yaffs_DIR* dir;
    struct yaffs_dirent* yaffs_d;

    dir = (yaffs_DIR*)(file->data);
    RT_ASSERT(dir != RT_NULL);

    /* make integer count, usually count is 1 */
    count = (count / sizeof(struct dirent)) * sizeof(struct dirent);
    if (count == 0)
    {
        return -EINVAL;
    }

    index = 0;
    /* usually, the while loop should only be looped only once! */
    while (1)
    {
        d = dirp + index;

        yaffs_d = yaffs_readdir(dir);
        if (yaffs_d == RT_NULL)
        {
            if (yaffsfs_GetLastError() == EBADF)
            {
                return -EBADF;
            }

            return -1; /* a general error */
        }

        /* write the rest feilds of struct dirent* dirp  */
        d->d_namlen = rt_strlen(yaffs_d->d_name);
        d->d_reclen = (rt_uint16_t)sizeof(struct dirent);
        rt_strncpy(d->d_name, yaffs_d->d_name, rt_strlen(yaffs_d->d_name) + 1);

        index++;
        if (index * sizeof(struct dirent) >= count)
            break;
    }

    if (index == 0)
        return yaffsfs_GetLastError();

    return index * sizeof(struct dirent);
}

static int dfs_yfile_poll(struct dfs_file* file, struct rt_pollreq* req)
{
    return -ENOSYS;
}

static int dfs_yfile_mmap(struct dfs_file* file, struct lwp_avl_struct* mmap)
{
    return -ENOSYS;
}

static int dfs_yfile_lock(struct dfs_file* file, struct file_lock* flock)
{
    return -ENOSYS;
}

static int dfs_yfile_flock(struct dfs_file* file, int operation, struct file_lock* flock)
{
    return -ENOSYS;
}

static const struct dfs_file_ops _fops =
{
    .open = dfs_yfile_open,
    .close = dfs_yfile_close,
    .ioctl = dfs_yfile_ioctl,
    .read = dfs_yfile_read,
    .write = dfs_yfile_write,
    .flush = dfs_yfile_flush,
    .lseek = dfs_yfile_lseek,
    .truncate = dfs_yfile_truncate,
    .getdents = dfs_yfile_getdents,
    .poll = dfs_yfile_poll,
    .mmap = dfs_yfile_mmap,
    .lock = dfs_yfile_lock,
    .flock = dfs_yfile_flock,
};

extern int rt_yaffs_start_up(rt_mtd_nand_t psMtdNandDev, const char* pcMountingPath);


static int dfs_yaffs_mount(struct dfs_mnt* mnt, unsigned long rwflag, const void* data)
{
    struct rt_mtd_nand_device* psMtdNandDev = RT_MTD_NAND_DEVICE(mnt->dev_id);
    if (psMtdNandDev == NULL)
    {
        return -1;
    }

    if (psMtdNandDev->priv)
    {
        goto out;
    }

    rt_yaffs_start_up(psMtdNandDev, mnt->fullpath);

out:

    mnt->data = psMtdNandDev->priv;
    if (yaffs_mount(mnt->fullpath) < 0)
        return yaffsfs_GetLastError();

    return 0;

}

static int dfs_yaffs_umount(struct dfs_mnt* mnt)
{
    extern void yaffs_remove_device(struct yaffs_dev* dev);

    if (yaffs_unmount(mnt->fullpath) < 0)
        return yaffsfs_GetLastError();

    return 0;
}

static int dfs_yaffs_mkfs(rt_device_t devid, const char* fs_name)
{
    extern int yaffs_format_reldev(struct yaffs_dev* dev,
                                   int unmount_flag,
                                   int force_unmount_flag,
                                   int remount_flag);

    rt_mtd_nand_t mtd;

    mtd = (rt_mtd_nand_t)devid;
    RT_ASSERT(mtd);

    if (!mtd->priv)
        return -1;

    return yaffs_format_reldev(mtd->priv, 1, 1, 1);
}

static int dfs_yaffs_readlink(struct dfs_dentry* dentry, char* buf, int len)
{
    RT_ASSERT(dentry != NULL);

    struct yaffs_dev* dev = dentry->vnode->data;
    RT_ASSERT(dev != NULL);

    return yaffs_readlink_reldir(dev->root_dir, dentry->pathname, buf, len);
}

static int dfs_yaffs_link(struct dfs_dentry* src_dentry, struct dfs_dentry* dst_dentry)
{
    RT_ASSERT(src_dentry != NULL);
    RT_ASSERT(dst_dentry != NULL);

    struct yaffs_dev* dev = src_dentry->vnode->data;
    RT_ASSERT(dev != NULL);

    return yaffs_link_reldir(dev->root_dir, src_dentry->pathname, dst_dentry->pathname);
}

static int dfs_yaffs_unlink(struct dfs_dentry* dentry)
{
    int result;

    struct yaffs_dev* dev = dentry->vnode->data;
    RT_ASSERT(dev != NULL);

    result = yaffs_unlink_reldev(dev, dentry->pathname);

    if (result < 0)
    {
        return yaffsfs_GetLastError();
    }

    return 0;
}

static int dfs_yaffs_symlink(struct dfs_dentry* parent_dentry, const char* target, const char* newpath)
{
    RT_ASSERT(parent_dentry != NULL);

    struct yaffs_dev* dev = parent_dentry->vnode->data;
    RT_ASSERT(dev != NULL);

    return yaffs_symlink_reldir(dev->root_dir, target, newpath);
}

static int dfs_yaffs_rename(struct dfs_dentry* old_dentry, struct dfs_dentry* new_dentry)
{
    int result;

    result = yaffs_rename_reldev(old_dentry->vnode->data, old_dentry->pathname, new_dentry->pathname);

    if (result < 0)
        return yaffsfs_GetLastError();

    return 0;
}

static int dfs_yaffs_stat(struct dfs_dentry* dentry, struct stat* st)
{
    int result;

    struct yaffs_stat s;
    struct dfs_mnt* mnt;

    mnt = dentry->mnt;
    RT_ASSERT(mnt != NULL);

    struct yaffs_dev* dev = mnt->data;
    RT_ASSERT(dev != NULL);

    result = yaffs_stat_reldir(dev->root_dir, dentry->pathname, &s);

    if (result < 0)
    {
        return yaffsfs_GetLastError();
    }

    /* convert to dfs stat structure */
    st->st_dev   = s.st_dev;
    st->st_mode  = s.st_mode;
    st->st_size  = s.st_size;
    st->st_nlink = s.st_nlink;
    st->st_uid   = s.st_uid;
    st->st_gid   = s.st_gid;
    st->st_mtime = s.yst_mtime;
    st->st_atime = s.yst_atime;
    st->st_ctime = s.yst_ctime;

    return 0;
}

static int dfs_yaffs_statfs(struct dfs_mnt* mnt, struct statfs* buf)
{
    rt_mtd_nand_t mtd;

    RT_ASSERT(mnt);
    mtd = (rt_mtd_nand_t)mnt->dev_id;
    RT_ASSERT(mtd);

    buf->f_bsize  = mtd->page_size;
    buf->f_blocks = mtd->block_end - mtd->block_start;
    buf->f_bfree  = yaffs_freespace_reldev(mtd->priv) / mtd->page_size;

    return 0;
}

static int dfs_yaffs_setattr(struct dfs_dentry* dentry, struct dfs_attr* attr)
{
    RT_ASSERT(dentry != NULL);

    struct yaffs_dev* dev = dentry->vnode->data;
    RT_ASSERT(dev != NULL);

    return yaffs_chmod_reldev(dev, dentry->pathname, attr->st_mode);
}

static struct dfs_vnode* dfs_yaffs_lookup(struct dfs_dentry* dentry)
{
    int result;
    struct dfs_vnode* vnode = RT_NULL;

    struct yaffs_stat s;
    struct dfs_mnt* mnt;

    mnt = dentry->mnt;
    RT_ASSERT(mnt != RT_NULL);

    struct yaffs_dev* dev = mnt->data;
    RT_ASSERT(dev != NULL);

    result = yaffs_stat_reldir(dev->root_dir, dentry->pathname, &s);

    if (result < 0)
    {
        return NULL;
    }

    vnode = dfs_vnode_create();
    if (vnode)
    {
        vnode->nlink        = 1;
        vnode->size         = s.st_size;
        vnode->mnt          = dentry->mnt;
        vnode->fops         = &_fops;
        vnode->uid          = s.st_uid;
        vnode->gid          = s.st_gid;
        vnode->atime.tv_sec = s.yst_atime;
        vnode->mtime.tv_sec = s.yst_mtime;
        vnode->ctime.tv_sec = s.yst_ctime;
        vnode->data         = yaffs_getdev(mnt->fullpath);
        vnode->mode         = s.st_mode;

        if (S_ISDIR(s.st_mode))
        {
            vnode->type = FT_DIRECTORY;
        }
        else
        {
            vnode->type = FT_REGULAR;
        }
    }

    return vnode;
}

static struct dfs_vnode* dfs_yaffs_create_vnode(struct dfs_dentry* dentry, int type, mode_t mode)
{
    struct dfs_vnode* vnode = RT_NULL;

    if (dentry == NULL || dentry->mnt == NULL || dentry->mnt->data == NULL)
    {
        return NULL;
    }

    vnode = dfs_vnode_create();
    if (vnode)
    {
        vnode->mnt  = dentry->mnt;
        vnode->size = 0;
        vnode->nlink = 1;
        vnode->fops = &_fops;
        vnode->data = yaffs_getdev(dentry->mnt->fullpath);
        vnode->mode = (type == FT_DIRECTORY) ? (S_IFDIR | mode) : (S_IFREG | mode);
    }

    return vnode;
}

static int dfs_yaffs_free_vnode(struct dfs_vnode* vnode)
{
    if (vnode != RT_NULL)
    {
        vnode->data = RT_NULL;
    }

    return RT_EOK;
}


static const struct dfs_filesystem_ops dfs_yaffs_ops =
{
    "yaffs",
    DFS_FS_FLAG_FULLPATH,
    .default_fops = &_fops,

    .mount = dfs_yaffs_mount,
    .umount = dfs_yaffs_umount,
    .mkfs = dfs_yaffs_mkfs,
    .readlink = dfs_yaffs_readlink,
    .link = dfs_yaffs_link,
    .unlink = dfs_yaffs_unlink,
    .symlink = dfs_yaffs_symlink,
    .rename = dfs_yaffs_rename,
    .stat = dfs_yaffs_stat,
    .statfs = dfs_yaffs_statfs,
    .setattr = dfs_yaffs_setattr,
    .lookup = dfs_yaffs_lookup,
    .create_vnode = dfs_yaffs_create_vnode,
    .free_vnode = dfs_yaffs_free_vnode,
};

static struct dfs_filesystem_type fs_ops =
{
    .fs_ops = &dfs_yaffs_ops,
    .next = RT_NULL
};

static int dfs_yaffs_init(void)
{
    /* Register yaffs file system */

    yaffsfs_OSInitialisation();
    return dfs_register(&fs_ops);
}

INIT_COMPONENT_EXPORT(dfs_yaffs_init);
