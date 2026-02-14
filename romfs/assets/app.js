(function () {
  'use strict';

  var L = {
    chinese: {
      navMyFiles: 'SD卡',
      quickAccess: '快捷访问',
      actions: '操作',
      addCurrentPath: '添加当前路径',
      newFolder: '新建文件夹',
      newShort: '新建',
      upload: '上传',
      language: '语言',
      help: '帮助',
      storageDefault: '剩余 — / 总计 —',
      storageTitle: 'SD 卡空间',
      storageFree: '剩余',
      storageTotal: '总计',
      searchPlaceholder: '在当前目录搜索…',
      colName: '名称',
      colSize: '大小',
      colMtime: '修改时间',
      emptyDir: '此目录为空',
      loading: '加载中…',
      loadFail: '加载失败，请重试',
      loadFailShort: '加载失败',
      cancel: '取消',
      confirm: '确定',
      download: '下载',
      copy: '复制',
      cut: '剪切',
      paste: '粘贴',
      rename: '重命名',
      delete: '删除',
      copying: '复制中…',
      moving: '移动中…',
      myFiles: '我的文件',
      breadcrumbSD: 'SD 卡',
      downloadConfirm: '是否下载该文件？',
      downloadLarge: '文件过大，是否下载？',
      downloadLargePreview: '文件过大（超过 512KB），请直接下载',
      loadingPreview: '加载中…',
      imageLoadFail: '图片加载失败',
      fileTooBigPreview: '无法加载文件内容',
      unsupportedPreview: '此文件类型不支持预览',
      transferBusy: '当前有传输进行中，请稍后再试',
      waitTransfer: '请等待当前传输完成',
      saveSuccess: '已保存',
      saveFail: '保存失败',
      folderCreated: '文件夹已创建',
      createFail: '创建失败',
      deleted: '已删除',
      deleteFail: '删除失败',
      deleteConfirm: '确定删除？',
      renamed: '已重命名',
      renameFail: '重命名失败',
      copied: '已复制到剪贴板',
      cutDone: '已剪切到剪贴板',
      pastePrompt: '请先复制或剪切一项',
      copyDone: '已复制',
      copyFail: '复制失败',
      moveDone: '已移动',
      moveFail: '移动失败',
      uploadSelected: '已选 {0} 个文件',
      uploadToPath: '上传到当前路径',
      cancelUpload: '取消上传',
      uploading: '上传中',
      helpTip: '在浏览器中访问 3DS 的 IP 即可管理 SD 卡文件',
      quickAccessNamePrompt: '快捷访问名称',
      quickAccessPathPrompt: '路径',
      added: '已添加',
      pleaseSelectFiles: '请先选择要上传的文件',
      uploadCancelled: '已取消上传',
      uploadComplete: '上传完成',
      uploadFailedCount: '{0} 个文件上传失败',
      transferStatusFail: '无法查询传输状态',
      clearSearch: '清除搜索',
      remove: '移除',
      removeQuickAccessConfirm: '确定移除此快捷访问？'
    },
    english: {
      navMyFiles: 'SD Card',
      quickAccess: 'Quick Access',
      actions: 'Actions',
      addCurrentPath: 'Add current path',
      newFolder: 'New folder',
      newShort: 'New',
      upload: 'Upload',
      language: 'Language',
      help: 'Help',
      storageDefault: 'Free — / Total —',
      storageTitle: 'SD card space',
      storageFree: 'Free',
      storageTotal: 'Total',
      searchPlaceholder: 'Search in current folder…',
      colName: 'Name',
      colSize: 'Size',
      colMtime: 'Modified',
      emptyDir: 'This folder is empty',
      loading: 'Loading…',
      loadFail: 'Load failed, please retry',
      loadFailShort: 'Load failed',
      cancel: 'Cancel',
      confirm: 'OK',
      download: 'Download',
      copy: 'Copy',
      cut: 'Cut',
      paste: 'Paste',
      rename: 'Rename',
      delete: 'Delete',
      copying: 'Copying…',
      moving: 'Moving…',
      myFiles: 'My Files',
      breadcrumbSD: 'SD Card',
      downloadConfirm: 'Download this file?',
      downloadLarge: 'File too large, download?',
      downloadLargePreview: 'File too large (over 512KB), please download directly',
      loadingPreview: 'Loading…',
      imageLoadFail: 'Failed to load image',
      fileTooBigPreview: 'Cannot load file content',
      unsupportedPreview: 'Preview not supported for this file type',
      transferBusy: 'A transfer is in progress, please try later',
      waitTransfer: 'Please wait for current transfer to complete',
      saveSuccess: 'Saved',
      saveFail: 'Save failed',
      folderCreated: 'Folder created',
      createFail: 'Create failed',
      deleted: 'Deleted',
      deleteFail: 'Delete failed',
      deleteConfirm: 'Delete?',
      renamed: 'Renamed',
      renameFail: 'Rename failed',
      copied: 'Copied to clipboard',
      cutDone: 'Cut to clipboard',
      pastePrompt: 'Copy or cut an item first',
      copyDone: 'Copied',
      copyFail: 'Copy failed',
      moveDone: 'Moved',
      moveFail: 'Move failed',
      uploadSelected: '{0} file(s) selected',
      uploadToPath: 'Upload to current path',
      cancelUpload: 'Cancel upload',
      uploading: 'Uploading',
      helpTip: 'Open the 3DS IP in your browser to manage SD card files',
      quickAccessNamePrompt: 'Quick access name',
      quickAccessPathPrompt: 'Path',
      added: 'Added',
      pleaseSelectFiles: 'Please select files to upload first',
      uploadCancelled: 'Upload cancelled',
      uploadComplete: 'Upload complete',
      uploadFailedCount: '{0} file(s) failed to upload',
      transferStatusFail: 'Failed to get transfer status',
      clearSearch: 'Clear search',
      remove: 'Remove',
      removeQuickAccessConfirm: 'Remove this quick access?'
    }
  };
  var currentLang = 'english';
  var quickAccessList = [];

  function t(key) {
    var s = (L[currentLang] && L[currentLang][key]) || (L.english && L.english[key]) || key;
    if (arguments.length > 1) {
      for (var i = 1; i < arguments.length; i++) s = s.replace('{' + (i - 1) + '}', String(arguments[i]));
    }
    return s;
  }

  function applyTranslations() {
    if (document.documentElement) document.documentElement.lang = currentLang === 'chinese' ? 'zh-CN' : 'en';
    document.querySelectorAll('[data-i18n]').forEach(function (el) {
      var key = el.getAttribute('data-i18n');
      if (key && L[currentLang] && L[currentLang][key]) el.textContent = t(key);
    });
    document.querySelectorAll('[data-i18n-placeholder]').forEach(function (el) {
      var key = el.getAttribute('data-i18n-placeholder');
      if (key && L[currentLang] && L[currentLang][key]) el.placeholder = t(key);
    });
    document.querySelectorAll('[data-i18n-title]').forEach(function (el) {
      var key = el.getAttribute('data-i18n-title');
      if (key && L[currentLang] && L[currentLang][key]) el.title = t(key);
    });
    document.querySelectorAll('[data-i18n-aria]').forEach(function (el) {
      var key = el.getAttribute('data-i18n-aria');
      if (key && L[currentLang] && L[currentLang][key]) el.setAttribute('aria-label', t(key));
    });
  }

  function loadConfig() {
    return fetch('/api/config')
      .then(function (res) { return res.ok ? res.json() : Promise.reject(); })
      .then(function (data) {
        if (data && (data.language === 'chinese' || data.language === 'english')) currentLang = data.language;
        quickAccessList = Array.isArray(data.quickAccess) ? data.quickAccess : [];
        applyTranslations();
        renderQuickAccess();
        updateLangButtons();
        updateSearchPlaceholder();
      })
      .catch(function () {
        applyTranslations();
        renderQuickAccess();
        updateLangButtons();
      });
  }

  function updateLangButtons() {
    var zh = document.getElementById('lang-zh');
    var en = document.getElementById('lang-en');
    if (zh) zh.classList.toggle('active', currentLang === 'chinese');
    if (en) en.classList.toggle('active', currentLang === 'english');
  }

  function saveConfig(updates, onDone) {
    fetch('/api/config')
      .then(function (res) { return res.ok ? res.json() : Promise.reject(); })
      .then(function (data) {
        var payload = { language: data.language || 'english', quickAccess: data.quickAccess || [] };
        if (updates.language != null) payload.language = updates.language;
        if (updates.quickAccess != null) payload.quickAccess = updates.quickAccess;
        return fetch('/api/config', {
          method: 'PUT',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify(payload)
        });
      })
      .then(function (r) { return r.ok ? r.json() : Promise.reject(); })
      .then(function () {
        if (updates.language != null) currentLang = updates.language;
        if (updates.quickAccess != null) quickAccessList = updates.quickAccess;
        applyTranslations();
        renderQuickAccess();
        updateLangButtons();
        refreshStorage();
        if (typeof onDone === 'function') onDone();
      })
      .catch(function () { if (typeof onDone === 'function') onDone(); });
  }

  function renderQuickAccess() {
    var ul = document.getElementById('quick-access-list');
    if (!ul) return;
    ul.innerHTML = '';
    var folderSvg = '<svg width="24" height="24" viewBox="0 0 24 24" fill="currentColor"><path d="M10 4H4c-1.1 0-1.99 .9-1.99 2L2 18c0 1.1 .9 2 2 2h16c1.1 0 2-.9 2-2V8c0-1.1-.9-2-2-2h-8l-2-2z"/></svg>';
    var allItems = [{ name: t('navMyFiles'), path: '' }].concat(quickAccessList);
    allItems.forEach(function (item, index) {
      var path = item.path || '';
      var isMyFiles = index === 0;
      var li = document.createElement('li');
      var wrap = document.createElement('div');
      wrap.className = 'quick-access-item-wrap';
      var btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'quick-access-item';
      btn.setAttribute('data-path', path);
      btn.title = path || (currentLang === 'chinese' ? 'SD 卡根目录' : 'SD card root');
      var iconSpan = document.createElement('span');
      iconSpan.className = 'sidebar-icon sidebar-icon-svg';
      iconSpan.setAttribute('aria-hidden', 'true');
      iconSpan.innerHTML = folderSvg;
      var nameSpan = document.createElement('span');
      nameSpan.className = 'quick-access-name';
      nameSpan.textContent = item.name || ('/' + path) || 'SD';
      btn.appendChild(iconSpan);
      btn.appendChild(nameSpan);
      btn.addEventListener('click', function () {
        closeSidebar();
        navigateTo(path);
      });
      wrap.appendChild(btn);
      if (!isMyFiles) {
        var delBtn = document.createElement('button');
        delBtn.type = 'button';
        delBtn.className = 'quick-access-delete';
        delBtn.setAttribute('aria-label', t('remove'));
        delBtn.title = t('remove');
        delBtn.innerHTML = '&#x2715;';
        delBtn.addEventListener('click', function (e) {
          e.preventDefault();
          e.stopPropagation();
          var item = quickAccessList[index - 1];
          var msg = t('removeQuickAccessConfirm') + (item && (item.name || item.path) ? '\n' + (item.name || item.path) : '');
          showConfirm(t('remove'), msg, function () {
            var next = quickAccessList.filter(function (_, i) { return i !== index - 1; });
            saveConfig({ quickAccess: next }, function () {
              showSnackbar(t('deleted'));
            });
          });
        });
        wrap.appendChild(delBtn);
      }
      li.appendChild(wrap);
      ul.appendChild(li);
    });
    updateSidebarActive();
  }

  var breadcrumb = document.getElementById('breadcrumb');
  var tbody = document.getElementById('file-table-body');
  var emptyState = document.getElementById('empty-state');
  var searchInput = document.getElementById('search-input');
  var uploadInput = document.getElementById('upload-input');
  var uploadQueuePanel = document.getElementById('upload-queue-panel');
  var uploadQueueLabel = document.getElementById('upload-queue-label');
  var uploadProgress = document.getElementById('upload-progress');
  var uploadProgressList = document.getElementById('upload-progress-list');
  var tableContainer = document.querySelector('.table-container');

  var currentPath = '';
  var historyList = [''];
  var historyIndex = 0;
  var selectedPath = null;
  var selectedIsDir = false;
  var clipboard = null;
  var pendingFiles = [];
  var sortBy = 'name';
  var sortOrder = 'asc';
  var searchQuery = '';
  var searchDebounceTimer = null;
  var snackbarTimer = null;
  var fileOpInProgress = false;
  var fileOpMode = '';  /* 'copy' | 'move' 进行中时显示用 */
  var currentUploadXhr = null;   /* 当前进行中的上传 XHR，用于取消 */
  var uploadCancelled = false;  /* 用户点击取消上传时置为 true */

  function showSnackbar(message, isError) {
    var el = document.getElementById('snackbar');
    if (!el) return;
    if (snackbarTimer) clearTimeout(snackbarTimer);
    el.textContent = message;
    el.classList.remove('snackbar--error');
    if (isError) el.classList.add('snackbar--error');
    el.classList.add('snackbar--show');
    snackbarTimer = setTimeout(function () {
      el.classList.remove('snackbar--show');
      snackbarTimer = null;
    }, 3200);
  }

  var modalOverlay = document.getElementById('modal-overlay');
  var modalTitle = document.getElementById('modal-title');
  var modalMessage = document.getElementById('modal-message');
  var modalInput = document.getElementById('modal-input');
  var modalBtnOk = document.getElementById('modal-btn-ok');
  var modalBtnCancel = document.getElementById('modal-btn-cancel');
  var modalKeyHandler = null;

  var previewOverlay = document.getElementById('preview-overlay');
  var previewContainer = document.querySelector('.preview-container');
  var previewTitle = document.getElementById('preview-title');
  var previewBody = document.getElementById('preview-body');
  var previewImage = document.getElementById('preview-image');
  var previewText = document.getElementById('preview-text');
  var previewUnsupported = document.getElementById('preview-unsupported');
  var previewSaveBtn = document.getElementById('preview-save');
  var previewKeyHandler = null;
  var previewCurrentPath = '';
  var previewCurrentName = '';
  var previewIsTextMode = false;
  var previewTextOriginalContent = '';  /* 与服务器一致的内容（刚加载或刚保存），用于控制下载按钮 */

  function hideModal() {
    if (!modalOverlay) return;
    if (modalKeyHandler) {
      document.removeEventListener('keydown', modalKeyHandler);
      modalKeyHandler = null;
    }
    modalOverlay.style.display = 'none';
    modalOverlay.setAttribute('aria-hidden', 'true');
    modalOverlay.onclick = null;
    document.body.style.overflow = '';
  }

  function isPreviewableImage(name) {
    if (!name || typeof name !== 'string') return false;
    var ext = name.split('.').pop().toLowerCase();
    return ['jpg', 'jpeg', 'png', 'gif', 'webp', 'bmp', 'svg'].indexOf(ext) !== -1;
  }

  function isPreviewableText(name) {
    if (!name || typeof name !== 'string') return false;
    var ext = name.split('.').pop().toLowerCase();
    var textExts = ['txt', 'log', 'json', 'xml', 'md', 'csv', 'cfg', 'ini', 'conf', 'js', 'css', 'html', 'htm', 'py', 'c', 'h', 'cpp', 'hpp', 'sh', 'bat', 'yml', 'yaml'];
    return textExts.indexOf(ext) !== -1;
  }

  var MAX_TEXT_PREVIEW_BYTES = 512 * 1024;   /* 512KB */
  var MAX_IMAGE_PREVIEW_BYTES = 2 * 1024 * 1024;  /* 2MB */

  function isOverPreviewSizeLimit(entry, isImage) {
    if (entry == null || entry.size == null) return false;
    var limit = isImage ? MAX_IMAGE_PREVIEW_BYTES : MAX_TEXT_PREVIEW_BYTES;
    return Number(entry.size) > limit;
  }

  function hidePreview() {
    if (!previewOverlay) return;
    if (previewKeyHandler) {
      document.removeEventListener('keydown', previewKeyHandler);
      previewKeyHandler = null;
    }
    previewOverlay.style.display = 'none';
    previewOverlay.setAttribute('aria-hidden', 'true');
    previewOverlay.onclick = null;
    if (previewImage) { previewImage.onerror = null; previewImage.style.display = 'none'; previewImage.src = ''; }
    if (previewText) { previewText.style.display = 'none'; previewText.value = ''; }
    if (previewUnsupported) { previewUnsupported.style.display = 'none'; previewUnsupported.textContent = ''; }
    if (previewSaveBtn) previewSaveBtn.style.display = 'none';
    previewIsTextMode = false;
    previewTextOriginalContent = '';
    document.body.style.overflow = '';
  }

  function showPreview(path, name) {
    if (!previewOverlay || !previewTitle || !previewBody) return;
    previewCurrentPath = path || '';
    previewCurrentName = name || (path ? path.split('/').pop() : '') || '下载';
    if (previewTitle) previewTitle.textContent = name || path || '预览';
    previewImage.onerror = null;
    previewImage.style.display = 'none';
    previewImage.src = '';
    previewText.style.display = 'none';
    previewText.value = '';
    previewUnsupported.style.display = 'none';
    previewUnsupported.textContent = '';
    previewUnsupported.classList.remove('preview-loading');
    if (previewSaveBtn) previewSaveBtn.style.display = 'none';
    previewIsTextMode = false;
    previewTextOriginalContent = '';
    if (previewContainer) previewContainer.classList.remove('preview-container--image');
    if (previewBody) {
      previewBody.classList.remove('preview-body--text');
      previewBody.classList.remove('preview-body--image');
    }
    var previewDownloadBtn = document.getElementById('preview-download');
    if (previewDownloadBtn) previewDownloadBtn.disabled = false;

    if (isPreviewableImage(name)) {
      previewUnsupported.textContent = t('loadingPreview');
      previewUnsupported.classList.add('preview-loading');
      previewUnsupported.style.display = 'block';
      previewImage.alt = name || '图片预览';
      previewImage.style.display = 'none';
      previewImage.onload = function () {
        if (previewContainer) previewContainer.classList.add('preview-container--image');
        if (previewBody) previewBody.classList.add('preview-body--image');
        previewImage.style.display = 'block';
        previewUnsupported.style.display = 'none';
        previewUnsupported.classList.remove('preview-loading');
      };
      previewImage.onerror = function () {
        previewImage.style.display = 'none';
        previewUnsupported.textContent = t('imageLoadFail');
        previewUnsupported.classList.remove('preview-loading');
        previewUnsupported.style.display = 'block';
      };
      previewImage.src = '/api/files/download?path=' + encodeURIComponent(path);
    } else if (isPreviewableText(name)) {
      previewUnsupported.textContent = t('loadingPreview');
      previewUnsupported.classList.add('preview-loading');
      previewUnsupported.style.display = 'block';
      var url = '/api/files/download?path=' + encodeURIComponent(path);
      fetch(url)
        .then(function (res) {
          if (!res.ok) throw new Error('HTTP ' + res.status);
          var cl = res.headers.get('content-length');
          var size = cl ? parseInt(cl, 10) : 0;
          if (size > 0 && size > MAX_TEXT_PREVIEW_BYTES) {
            previewUnsupported.textContent = t('downloadLargePreview');
            previewUnsupported.classList.remove('preview-loading');
            previewUnsupported.style.display = 'block';
            return;
          }
          return res.text().then(function (text) {
            previewUnsupported.style.display = 'none';
            previewUnsupported.classList.remove('preview-loading');
            if (text.length > MAX_TEXT_PREVIEW_BYTES) {
              text = text.substring(0, MAX_TEXT_PREVIEW_BYTES) + '\n\n… 已截断预览';
            }
            if (previewBody) previewBody.classList.add('preview-body--text');
            previewTextOriginalContent = text;
            previewText.value = text;
            previewText.style.display = 'block';
            if (previewSaveBtn) previewSaveBtn.style.display = '';
            previewIsTextMode = true;
            var downloadBtn = document.getElementById('preview-download');
            if (downloadBtn) downloadBtn.disabled = false;
          });
        })
        .catch(function () {
          previewUnsupported.textContent = t('fileTooBigPreview');
          previewUnsupported.classList.remove('preview-loading');
          previewUnsupported.style.display = 'block';
        });
    } else {
      previewUnsupported.textContent = t('unsupportedPreview');
      previewUnsupported.style.display = 'block';
    }

    previewOverlay.style.display = 'flex';
    previewOverlay.setAttribute('aria-hidden', 'false');
    document.body.style.overflow = 'hidden';
    previewKeyHandler = function (e) {
      if (e.key === 'Escape') hidePreview();
    };
    document.addEventListener('keydown', previewKeyHandler);
    previewOverlay.onclick = function (e) {
      if (e.target === previewOverlay) hidePreview();
    };
  }

  function doDownload(path, filename) {
    var url = '/api/files/download?path=' + encodeURIComponent(path);
    var name = filename || path.split('/').pop() || 'download';
    fetch('/api/transfer/status')
      .then(function (res) { return res.ok ? res.json() : null; })
      .then(function (data) {
        if (data && data.busy) {
          showSnackbar(t('transferBusy'), true);
          return;
        }
        var a = document.createElement('a');
        a.href = url;
        a.download = name;
        a.rel = 'noopener';
        a.target = '_blank';
        a.style.display = 'none';
        document.body.appendChild(a);
        a.click();
        document.body.removeChild(a);
      })
      .catch(function () { showSnackbar(t('transferStatusFail'), true); });
  }

  /** 通过 upload 接口保存文本（同名覆盖），path 为文件完整路径，content 为文本内容 */
  function saveTextViaUpload(path, filename, content) {
    var dir = parentPath(path);
    var url = '/api/upload?path=' + encodeURIComponent(dir) + '&overwrite=1';
    return fetch('/api/transfer/status')
      .then(function (res) { return res.ok ? res.json() : null; })
      .then(function (data) {
        if (data && data.busy) throw new Error('请等待当前传输完成');
        var formData = new FormData();
        formData.append('file', new File([content], filename || path.split('/').pop() || 'file.txt'));
        return fetch(url, { method: 'POST', body: formData });
      })
      .then(function (r) {
        if (!r.ok) throw new Error(r.status === 503 ? '请等待当前传输完成' : 'HTTP ' + r.status);
        return r.json().catch(function () { return {}; });
      })
      .then(function (data) {
        if (data && data.ok === false && data.error) throw new Error(data.error);
        return data;
      });
  }

  function showConfirm(title, message, onConfirm, onCancel) {
    if (!modalOverlay || !modalTitle || !modalMessage) return;
    modalTitle.textContent = title || '确认';
    modalMessage.textContent = message || '';
    modalMessage.style.display = message ? 'block' : 'none';
    if (modalInput) modalInput.style.display = 'none';
    modalOverlay.style.display = 'flex';
    modalOverlay.setAttribute('aria-hidden', 'false');
    document.body.style.overflow = 'hidden';

    function doConfirm() {
      hideModal();
      if (typeof onConfirm === 'function') onConfirm();
    }
    function doCancel() {
      hideModal();
      if (typeof onCancel === 'function') onCancel();
    }

    if (modalBtnOk) modalBtnOk.onclick = doConfirm;
    if (modalBtnCancel) {
      modalBtnCancel.onclick = doCancel;
      modalBtnCancel.style.display = '';
    }
    if (modalBtnOk) modalBtnOk.textContent = t('confirm');

    modalKeyHandler = function (e) {
      if (e.key === 'Escape') doCancel();
    };
    document.addEventListener('keydown', modalKeyHandler);
    modalOverlay.onclick = function (e) {
      if (e.target === modalOverlay) doCancel();
    };
  }

  function showPrompt(title, defaultValue, onOk, onCancel) {
    if (!modalOverlay || !modalTitle || !modalInput) return;
    modalTitle.textContent = title || '';
    if (modalMessage) modalMessage.style.display = 'none';
    modalInput.style.display = 'block';
    modalInput.value = defaultValue != null ? String(defaultValue) : '';
    modalInput.placeholder = '';
    modalOverlay.style.display = 'flex';
    modalOverlay.setAttribute('aria-hidden', 'false');
    document.body.style.overflow = 'hidden';

    function doOk() {
      var val = modalInput.value.trim();
      hideModal();
      if (typeof onOk === 'function') onOk(val);
    }
    function doCancel() {
      hideModal();
      if (typeof onCancel === 'function') onCancel();
    }

    if (modalBtnOk) modalBtnOk.onclick = doOk;
    if (modalBtnCancel) {
      modalBtnCancel.onclick = doCancel;
      modalBtnCancel.style.display = '';
    }
    if (modalBtnOk) modalBtnOk.textContent = t('confirm');

    modalKeyHandler = function (e) {
      if (e.key === 'Escape') doCancel();
    };
    document.addEventListener('keydown', modalKeyHandler);
    modalOverlay.onclick = function (e) {
      if (e.target === modalOverlay) doCancel();
    };
    modalInput.onkeydown = function (e) {
      if (e.key === 'Enter') {
        e.preventDefault();
        doOk();
      }
    };
    setTimeout(function () {
      modalInput.focus();
      modalInput.select();
    }, 50);
  }

  function buildPath(base, name) {
    if (!base) return name;
    return base.endsWith('/') ? base + name : base + '/' + name;
  }

  function parentPath(p) {
    if (!p) return '';
    var idx = p.lastIndexOf('/');
    return idx <= 0 ? '' : p.substring(0, idx);
  }

  function pathSegments(p) {
    if (!p || !String(p).trim()) return [];
    return String(p).split('/').filter(Boolean);
  }

  function humanSize(bytes) {
    if (bytes == null) return '';
    var b = Number(bytes);
    if (!isFinite(b)) return '';
    if (b < 1024) return b + ' B';
    var units = ['KB', 'MB', 'GB'];
    var v = b / 1024;
    var i = 0;
    while (v >= 1024 && i < units.length - 1) {
      v /= 1024;
      i++;
    }
    return v.toFixed(1) + ' ' + units[i];
  }

  function humanSpeed(bytesPerSecond) {
    if (bytesPerSecond == null || !isFinite(bytesPerSecond) || bytesPerSecond < 0) return '';
    var b = bytesPerSecond;
    if (b < 1024) return b.toFixed(0) + ' B/s';
    var units = ['KB/s', 'MB/s', 'GB/s'];
    var v = b / 1024;
    var i = 0;
    while (v >= 1024 && i < units.length - 1) {
      v /= 1024;
      i++;
    }
    return v.toFixed(1) + ' ' + units[i];
  }

  function formatAbsoluteDate(sec) {
    if (sec == null || sec <= 0) return '—';
    var d = new Date(sec * 1000);
    return isNaN(d.getTime()) ? '—' : d.toLocaleDateString(undefined, { year: 'numeric', month: 'numeric', day: 'numeric' });
  }

  function formatBytes(bytes) {
    if (bytes == null || isNaN(bytes) || bytes < 0) return '—';
    if (bytes === 0) return '0 B';
    var u = ['B', 'KB', 'MB', 'GB', 'TB'];
    var i = 0;
    var n = Number(bytes);
    while (n >= 1024 && i < u.length - 1) { n /= 1024; i++; }
    return (i === 0 ? n : n.toFixed(1)) + ' ' + u[i];
  }

  function refreshStorage() {
    var textEl = document.getElementById('storage-info');
    var barEl = document.getElementById('storage-bar');
    var fillEl = document.getElementById('storage-bar-fill');
    if (!textEl) return;
    fetch('/api/storage')
      .then(function (res) { return res.ok ? res.json() : Promise.reject(); })
      .then(function (data) {
        if (data && data.ok && data.free != null && data.total != null && data.total > 0) {
          var used = data.total - data.free;
          var pct = Math.min(100, Math.round((used / data.total) * 100));
          if (fillEl) {
            fillEl.style.width = pct + '%';
          }
          if (barEl) {
            barEl.setAttribute('aria-valuenow', pct);
            barEl.title = t('storageFree') + ' ' + formatBytes(used) + ' / ' + t('storageTotal') + ' ' + formatBytes(data.total);
          }
          textEl.textContent = t('storageFree') + ' ' + formatBytes(data.free) + ' / ' + t('storageTotal') + ' ' + formatBytes(data.total);
        } else {
          if (fillEl) fillEl.style.width = '0%';
          if (barEl) barEl.setAttribute('aria-valuenow', 0);
          textEl.textContent = t('storageDefault');
        }
      })
      .catch(function () {
        if (fillEl) fillEl.style.width = '0%';
        if (barEl) barEl.setAttribute('aria-valuenow', 0);
        textEl.textContent = t('storageDefault');
      });
  }

  function buildListUrl() {
    var params = new URLSearchParams();
    if (currentPath) params.set('path', currentPath);
    var qs = params.toString();
    return qs ? '/api/files?' + qs : '/api/files';
  }

  function getPathUrl(path) {
    var base = (typeof location !== 'undefined' && location.pathname) ? location.pathname : '/';
    if (!path) return base;
    return base + '?path=' + encodeURIComponent(path);
  }

  function getInitialPathFromUrl() {
    try {
      if (typeof location === 'undefined' || !location.search) return '';
      var params = new URLSearchParams(location.search);
      if (params.has('path')) return decodeURIComponent(params.get('path'));
    } catch (e) {}
    return '';
  }

  function buildHistoryFromPath(pathStr) {
    if (!pathStr || !String(pathStr).trim()) return { list: [''], index: 0 };
    var segs = String(pathStr).split('/').filter(Boolean);
    var list = [''];
    for (var i = 0; i < segs.length; i++) {
      list.push(list[list.length - 1] ? list[list.length - 1] + '/' + segs[i] : segs[i]);
    }
    return { list: list, index: list.length - 1 };
  }

  var currentDirRawList = [];

  function applyFilterAndSort(rawList) {
    if (!Array.isArray(rawList)) return [];
    var q = (searchQuery || '').trim().toLowerCase();
    var list = q
      ? rawList.filter(function (e) { return (e.name || '').toLowerCase().indexOf(q) !== -1; })
      : rawList.slice();
    var mult = sortOrder === 'asc' ? 1 : -1;
    list.sort(function (a, b) {
      var adir = a.dir ? 1 : 0;
      var bdir = b.dir ? 1 : 0;
      if (adir !== bdir) return bdir - adir;
      if (sortBy === 'name') {
        return mult * (a.name || '').toLowerCase().localeCompare((b.name || '').toLowerCase());
      }
      if (sortBy === 'size') {
        var asz = adir ? 0 : (a.size != null ? a.size : 0);
        var bsz = bdir ? 0 : (b.size != null ? b.size : 0);
        return mult * (asz - bsz);
      }
      if (sortBy === 'mtime') {
        var am = a.mtime != null ? a.mtime : 0;
        var bm = b.mtime != null ? b.mtime : 0;
        return mult * (am - bm);
      }
      return 0;
    });
    return list;
  }

  function showListLoading() {
    if (emptyState) {
      var p = emptyState.querySelector('p');
      if (p) p.textContent = t('loading');
      emptyState.classList.remove('empty-state--error');
      emptyState.style.display = 'block';
    }
    if (tableContainer) tableContainer.style.display = 'none';
  }

  function showListFailure() {
    if (emptyState) {
      var p = emptyState.querySelector('p');
      if (p) p.textContent = t('loadFail');
      emptyState.classList.add('empty-state--error');
      emptyState.style.display = 'block';
    }
    if (tableContainer) tableContainer.style.display = 'none';
    showSnackbar(t('loadFailShort'), true);
  }

  function renderBreadcrumb() {
    if (!breadcrumb) return;
    var pathBack = document.getElementById('path-back');
    if (pathBack) pathBack.classList.toggle('content-path-back--disabled', historyIndex <= 0);
    var pathForward = document.getElementById('path-forward');
    if (pathForward) pathForward.classList.toggle('content-path-back--disabled', historyIndex >= historyList.length - 1);
    var segments = pathSegments(currentPath);
    var html = '<a href="javascript:void(0)" data-path="">' + t('breadcrumbSD') + '</a>';
    var acc = '';
    segments.forEach(function (seg) {
      acc = acc ? acc + '/' + seg : seg;
      html += '<span class="sep"> / </span><a href="javascript:void(0)" data-path="' + encodeURIComponent(acc) + '">' + escapeHtml(seg) + '</a>';
    });
    breadcrumb.innerHTML = html;
    breadcrumb.querySelectorAll('a').forEach(function (a) {
      a.addEventListener('click', function () {
        var raw = a.getAttribute('data-path');
        var p = '';
        try {
          p = raw != null ? decodeURIComponent(raw) : '';
        } catch (e) {
          p = raw || '';
        }
        navigateTo(p);
      });
    });
  }

  function escapeHtml(s) {
    if (!s) return '';
    var div = document.createElement('div');
    div.textContent = s;
    return div.innerHTML;
  }

  function renderFiles(list) {
    if (!Array.isArray(list)) {
      return;
    }

    if (tbody) {
      tbody.innerHTML = '';
      list.forEach(function (entry) {
        var fullPath = buildPath(currentPath, entry.name);
        var tr = document.createElement('tr');
        tr.dataset.path = fullPath;
        tr.dataset.dir = entry.dir ? '1' : '0';
        if (selectedPath === fullPath) tr.classList.add('selected');

        var tdName = document.createElement('td');
        tdName.className = 'col-name';
        tdName.title = entry.name || '';
        var iconSpan = document.createElement('span');
        iconSpan.className = 'file-icon';
        iconSpan.setAttribute('aria-hidden', 'true');
        iconSpan.innerHTML = entry.dir
          ? '<svg class="file-icon-svg" width="20" height="20" viewBox="0 0 24 24" fill="currentColor"><path d="M10 4H4c-1.1 0-1.99 .9-1.99 2L2 18c0 1.1 .9 2 2 2h16c1.1 0 2-.9 2-2V8c0-1.1-.9-2-2-2h-8l-2-2z"/></svg>'
          : '<svg class="file-icon-svg" width="20" height="20" viewBox="0 0 24 24" fill="currentColor"><path d="M14 2H6c-1.1 0-1.99 .9-1.99 2L4 20c0 1.1 .89 2 1.99 2H18c1.1 0 2-.9 2-2V8l-6-6zm2 16H8v-2h8v2zm0-4H8v-2h8v2zm-3-5V3.5L18.5 9H13z"/></svg>';
        tdName.appendChild(iconSpan);
        var nameWrap = document.createElement('span');
        nameWrap.className = 'file-name-cell';
        nameWrap.textContent = entry.name;
        tdName.appendChild(nameWrap);
        function openFile() {
          var doDownloadConfirm = function () {
            showConfirm(t('download'), t('downloadConfirm'), function () { doDownload(fullPath, entry.name); });
          };
          if (isPreviewableImage(entry.name)) {
            if (isOverPreviewSizeLimit(entry, true)) {
              showConfirm(t('download'), t('downloadLarge'), function () { doDownload(fullPath, entry.name); });
            } else {
              showPreview(fullPath, entry.name);
            }
          } else if (isPreviewableText(entry.name)) {
            if (isOverPreviewSizeLimit(entry, false)) {
              showConfirm(t('download'), t('downloadLarge'), function () { doDownload(fullPath, entry.name); });
            } else {
              showPreview(fullPath, entry.name);
            }
          } else {
            doDownloadConfirm();
          }
        }
        tr.addEventListener('click', function () {
          if (entry.dir) {
            if (selectedPath === fullPath) {
              navigateTo(fullPath);
              return;
            }
            selectedPath = fullPath;
            selectedIsDir = true;
            tbody.querySelectorAll('tr').forEach(function (r) { r.classList.remove('selected'); });
            tr.classList.add('selected');
            updateActionBar();
            return;
          }
          if (selectedPath === fullPath) {
            openFile();
            return;
          }
          selectedPath = fullPath;
          selectedIsDir = false;
          tbody.querySelectorAll('tr').forEach(function (r) { r.classList.remove('selected'); });
          tr.classList.add('selected');
          updateActionBar();
        });
        tr.appendChild(tdName);

        var tdSize = document.createElement('td');
        tdSize.className = 'col-size';
        tdSize.textContent = entry.dir ? '—' : humanSize(entry.size);
        tr.appendChild(tdSize);

        var tdMtime = document.createElement('td');
        tdMtime.className = 'col-mtime';
        tdMtime.textContent = (entry.mtime != null && entry.mtime > 0) ? formatAbsoluteDate(entry.mtime) : '—';
        tr.appendChild(tdMtime);

        tbody.appendChild(tr);
      });
    }

    if (emptyState) {
      var p = emptyState.querySelector('p');
      if (p) p.textContent = t('emptyDir');
      emptyState.classList.remove('empty-state--error');
      emptyState.style.display = list.length === 0 ? 'block' : 'none';
    }
    if (tableContainer) tableContainer.style.display = list.length === 0 ? 'none' : 'flex';

    updateSearchBanner(list.length);
    updateSidebarActive();
    updateActionBar();
  }

  function updateSearchBanner(displayedCount) {
    var banner = document.getElementById('search-result-banner');
    if (!banner) return;
    var q = (searchQuery || '').trim();
    if (!q) {
      banner.style.display = 'none';
      return;
    }
    var textEl = banner.querySelector('.search-result-banner-text');
    if (textEl) textEl.textContent = (currentLang === 'chinese' ? '当前目录内搜索「' + escapeHtml(q) + '」的结果，共 ' + displayedCount + ' 项' : 'Search for 「' + escapeHtml(q) + '」: ' + displayedCount + ' item(s)');
    banner.style.display = 'flex';
  }

  function updateSidebarActive() {
    document.querySelectorAll('.quick-access-item').forEach(function (btn) {
      var p = btn.getAttribute('data-path');
      btn.classList.toggle('sidebar-item--active', p === currentPath);
    });
  }

  function updateActionBar() {
    var hasSelection = selectedPath != null;
    var hasClipboard = clipboard != null;
    var downloadBtn = document.getElementById('act-download');
    var copyBtn = document.getElementById('act-copy');
    var cutBtn = document.getElementById('act-cut');
    var pasteBtn = document.getElementById('act-paste');
    var renameBtn = document.getElementById('act-rename');
    var deleteBtn = document.getElementById('act-delete');
    var disabled = !hasSelection || selectedIsDir;
    if (downloadBtn) downloadBtn.disabled = disabled;
    if (copyBtn) copyBtn.disabled = fileOpInProgress || !hasSelection;
    if (cutBtn) cutBtn.disabled = fileOpInProgress || !hasSelection;
    var sameDirAsClipboard = hasClipboard && (parentPath(clipboard.path) === (currentPath || ''));
    if (pasteBtn) {
      var pasteText = pasteBtn.querySelector('.top-bar-btn-text');
      if (pasteText) pasteText.textContent = fileOpInProgress ? (fileOpMode === 'copy' ? t('copying') : t('moving')) : t('paste');
      if (fileOpInProgress) {
        pasteBtn.disabled = true;
        pasteBtn.classList.add('top-bar-btn--busy');
      } else {
        pasteBtn.disabled = !hasClipboard || sameDirAsClipboard;
        pasteBtn.classList.remove('top-bar-btn--busy');
      }
    }
    if (renameBtn) renameBtn.disabled = fileOpInProgress || !hasSelection;
    if (deleteBtn) deleteBtn.disabled = fileOpInProgress || !hasSelection;
    var actionIds = ['download', 'copy', 'cut', 'paste', 'rename', 'delete'];
    actionIds.forEach(function (id) {
      var mainEl = document.getElementById('act-' + id);
      var bottomEl = document.getElementById('act-' + id + '-bottom');
      if (mainEl && bottomEl) {
        bottomEl.disabled = mainEl.disabled;
        if (id === 'paste') {
          var textSpan = bottomEl.querySelector('.bottom-bar-btn-text');
          if (textSpan) textSpan.textContent = fileOpInProgress ? (fileOpMode === 'copy' ? t('copying') : t('moving')) : t('paste');
          bottomEl.classList.toggle('bottom-bar-btn--busy', fileOpInProgress);
        }
      }
    });
  }

  function navigateTo(path, opts) {
    var pathStr = typeof path === 'string' ? path : '';
    if (opts && opts.replaceState) {
      currentPath = pathStr;
      if (opts.historyList) historyList = opts.historyList;
      if (opts.historyIndex != null) historyIndex = opts.historyIndex;
      history.replaceState(
        { path: currentPath, historyList: historyList.slice(), historyIndex: historyIndex },
        '',
        getPathUrl(currentPath)
      );
    } else if (opts && opts.fromHistory) {
      currentPath = pathStr;
      historyIndex = opts.historyIndex;
      if (opts.historyList) historyList = opts.historyList;
    } else {
      historyList = historyList.slice(0, historyIndex + 1);
      if (pathStr !== historyList[historyIndex]) {
        historyList.push(pathStr);
        historyIndex = historyList.length - 1;
      }
      currentPath = pathStr;
      history.pushState(
        { path: currentPath, historyList: historyList.slice(), historyIndex: historyIndex },
        '',
        getPathUrl(currentPath)
      );
    }
    renderBreadcrumb();
    showListLoading();
    fetch(buildListUrl())
      .then(function (res) {
        if (!res.ok) throw new Error('HTTP ' + res.status);
        return res.json();
      })
      .then(function (data) {
        currentDirRawList = Array.isArray(data) ? data : [];
        renderFiles(applyFilterAndSort(currentDirRawList));
        refreshStorage();
      })
      .catch(function () {
        currentDirRawList = [];
        showListFailure();
      });
  }

  function applySort(newSort) {
    if (newSort === sortBy) {
      sortOrder = sortOrder === 'asc' ? 'desc' : 'asc';
    } else {
      sortBy = newSort;
      sortOrder = 'asc';
    }
    document.querySelectorAll('.th-sort').forEach(function (btn) {
      var isActive = btn.getAttribute('data-sort') === sortBy;
      btn.classList.toggle('active', isActive);
      var arrow = btn.querySelector('.th-sort-arrow');
      if (arrow) arrow.textContent = isActive ? (sortOrder === 'asc' ? ' ↑' : ' ↓') : '';
    });
    renderFiles(applyFilterAndSort(currentDirRawList));
  }

  function apiMkdir(path) {
    return fetch('/api/files/mkdir', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ path: path })
    }).then(function (r) {
      if (!r.ok) throw new Error();
      return r.json();
    });
  }

  function apiDelete(path) {
    return fetch('/api/files?path=' + encodeURIComponent(path), { method: 'DELETE' })
      .then(function (r) {
        if (!r.ok) throw new Error();
        return r.json();
      });
  }

  function apiRename(from, to) {
    return fetch('/api/files/rename', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ from: from, to: to })
    }).then(function (r) {
      if (!r.ok) throw new Error();
      return r.json();
    });
  }

  function apiCopy(from, destDir) {
    return fetch('/api/files/copy', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ from: from, to: destDir })
    }).then(function (r) {
      if (!r.ok) throw new Error();
      return r.json();
    });
  }

  function apiMove(from, destDir) {
    return fetch('/api/files/move', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ from: from, to: destDir })
    }).then(function (r) {
      if (!r.ok) throw new Error();
      return r.json();
    });
  }

  function updatePendingDisplay() {
    var n = pendingFiles.length;
    if (uploadQueueLabel) uploadQueueLabel.textContent = t('uploadSelected', n);
    if (uploadQueuePanel) uploadQueuePanel.style.display = n > 0 ? 'block' : 'none';
  }

  function addFiles(files) {
    if (!files || !files.length) return;
    for (var i = 0; i < files.length; i++) pendingFiles.push(files[i]);
    updatePendingDisplay();
  }

  function showUploadProgress(visible) {
    if (uploadProgress) uploadProgress.style.display = visible ? 'block' : 'none';
    if (uploadQueuePanel && visible) uploadQueuePanel.style.display = 'none';
  }

  function updateFileProgressRow(labelEl, barEl, loaded, total, fileName, speedBps) {
    var totalKnown = total > 0;
    var pct = totalKnown ? Math.round((loaded / total) * 100) : 0;
    if (barEl) { barEl.value = pct; barEl.max = 100; }
    var loadedStr = humanSize(loaded);
    var totalStr = totalKnown ? humanSize(total) : '?';
    var speedStr = (speedBps != null && speedBps > 0) ? humanSpeed(speedBps) : '';
    var main = totalKnown ? (fileName || '') + ' ' + loadedStr + ' / ' + totalStr + ' (' + pct + '%)' : (fileName || '') + ' ' + loadedStr;
    if (labelEl) labelEl.textContent = speedStr ? main + ' ' + speedStr : main;
  }

  /** 批量上传由 JS 串行执行，同一时刻只发起一个上传请求，与后端“单传输”限制一致 */
  function runUpload() {
    if (pendingFiles.length === 0) {
      showSnackbar(t('pleaseSelectFiles'), true);
      return;
    }
    fetch('/api/transfer/status')
      .then(function (res) { return res.ok ? res.json() : null; })
      .then(function (data) {
        if (data && data.busy) {
          showSnackbar(t('transferBusy'), true);
          return;
        }
        runUploadStart();
      })
      .catch(function () { showSnackbar(t('transferStatusFail'), true); });
  }

  function runUploadStart() {
    var files = pendingFiles.slice();
    pendingFiles = [];
    updatePendingDisplay();

    var baseUrl = '/api/upload';
    var sep = '?';
    if (currentPath) {
      baseUrl += sep + 'path=' + encodeURIComponent(currentPath);
      sep = '&';
    }

    showUploadProgress(true);
    uploadProgressList.innerHTML = '';
    uploadCancelled = false;
    var completed = 0;
    var failed = 0;
    var totalFiles = files.length;
    var allTimers = [];
    var currentIndex = 0;

    function checkAllDone() {
      if (!uploadCancelled && completed + failed < totalFiles) return;
      allTimers.forEach(function (t) { clearInterval(t); });
      showUploadProgress(false);
      if (uploadCancelled) {
        showSnackbar(t('uploadCancelled'));
      } else if (failed === 0) {
        navigateTo(currentPath);
        showSnackbar(t('uploadComplete'));
      } else {
        showSnackbar(t('uploadFailedCount', failed), true);
      }
    }

    function uploadNext() {
      if (uploadCancelled || currentIndex >= totalFiles) {
        checkAllDone();
        return;
      }
      var index = currentIndex;
      var file = files[index];
      var uploadId = 'u' + Date.now() + '_' + index + '_' + Math.random().toString(36).slice(2, 10);
      var url = baseUrl + sep + 'upload_id=' + encodeURIComponent(uploadId);

      var item = document.createElement('div');
      item.className = 'upload-progress-item';
      var label = document.createElement('span');
      label.className = 'upload-progress-label';
      var bar = document.createElement('progress');
      bar.value = 0;
      bar.max = 100;
      item.appendChild(label);
      item.appendChild(bar);
      uploadProgressList.appendChild(item);
      updateFileProgressRow(label, bar, 0, file.size, file.name, null);

      var lastReceived = 0;
      var lastTime = 0;
      var progressTimer = setInterval(function () {
        fetch('/api/upload/progress?upload_id=' + encodeURIComponent(uploadId))
          .then(function (res) { return res.ok ? res.json() : null; })
          .then(function (data) {
            if (!data || !data.active || !data.total) return;
            var now = Date.now();
            var speedBps = null;
            if (lastTime > 0 && now - lastTime >= 150) speedBps = (data.received - lastReceived) / ((now - lastTime) / 1000);
            lastReceived = data.received;
            lastTime = now;
            updateFileProgressRow(label, bar, data.received, data.total, file.name, speedBps);
          })
          .catch(function () {});
      }, 1000);
      allTimers.push(progressTimer);

      var formData = new FormData();
      formData.append('file', file);
      var xhr = new XMLHttpRequest();

      function done(success) {
        currentUploadXhr = null;
        clearInterval(progressTimer);
        if (success) completed++; else failed++;
        item.classList.add(success ? 'done' : 'failed');
        label.textContent = file.name + (success ? ' — 完成' : ' — 失败');
        bar.style.display = 'none';
        if (!success && xhr.status === 503) {
          showSnackbar(t('waitTransfer'), true);
        }
        currentIndex++;
        uploadNext();
      }

      xhr.addEventListener('load', function () { done(xhr.status >= 200 && xhr.status < 300); });
      xhr.addEventListener('error', function () { done(false); });
      xhr.addEventListener('abort', function () { done(false); });
      xhr.open('POST', url);
      currentUploadXhr = xhr;
      xhr.send(formData);
    }

    uploadNext();
  }

  function closeSidebar() {
    var sidebar = document.querySelector('.sidebar');
    var overlay = document.getElementById('sidebar-overlay');
    var btn = document.getElementById('btn-sidebar-toggle');
    if (sidebar) sidebar.classList.remove('sidebar--open');
    if (overlay) overlay.classList.remove('sidebar-overlay--visible');
    document.body.classList.remove('sidebar-open');
    if (btn) {
      btn.setAttribute('aria-expanded', 'false');
      btn.setAttribute('aria-label', '打开侧边栏');
    }
  }

  function openSidebar() {
    var sidebar = document.querySelector('.sidebar');
    var overlay = document.getElementById('sidebar-overlay');
    var btn = document.getElementById('btn-sidebar-toggle');
    if (sidebar) sidebar.classList.add('sidebar--open');
    if (overlay) overlay.classList.add('sidebar-overlay--visible');
    document.body.classList.add('sidebar-open');
    if (btn) {
      btn.setAttribute('aria-expanded', 'true');
      btn.setAttribute('aria-label', '关闭侧边栏');
    }
  }

  function toggleSidebar() {
    var sidebar = document.querySelector('.sidebar');
    if (sidebar && sidebar.classList.contains('sidebar--open')) closeSidebar();
    else openSidebar();
  }

  function initEvents() {
    window.addEventListener('popstate', function (e) {
      if (!e.state || e.state.path === undefined) return;
      var newIndex = e.state.historyIndex != null ? e.state.historyIndex : 0;
      historyIndex = newIndex;
      if (newIndex >= historyList.length || historyList[newIndex] !== e.state.path) {
        historyList = e.state.historyList || [e.state.path];
      }
      navigateTo(e.state.path, { fromHistory: true, historyIndex: historyIndex });
    });

    var sidebarToggle = document.getElementById('btn-sidebar-toggle');
    if (sidebarToggle) sidebarToggle.addEventListener('click', toggleSidebar);
    var sidebarOverlay = document.getElementById('sidebar-overlay');
    if (sidebarOverlay) sidebarOverlay.addEventListener('click', closeSidebar);

    var pathBack = document.getElementById('path-back');
    if (pathBack) pathBack.addEventListener('click', function () {
      if (historyIndex <= 0) return;
      history.back();
    });
    var pathForward = document.getElementById('path-forward');
    if (pathForward) pathForward.addEventListener('click', function () {
      if (historyIndex >= historyList.length - 1) return;
      history.forward();
    });

    var btnAddQuick = document.getElementById('btn-add-quick');
    if (btnAddQuick) btnAddQuick.addEventListener('click', function () {
      closeSidebar();
      var path = currentPath || '';
      showPrompt(t('quickAccessNamePrompt'), path.split('/').pop() || path || 'SD', function (name) {
        if (!name) return;
        var next = quickAccessList.slice();
        next.push({ name: name.trim(), path: path });
        saveConfig({ quickAccess: next }, function () {
          showSnackbar(t('added'));
        });
      });
    });

    var langZh = document.getElementById('lang-zh');
    var langEn = document.getElementById('lang-en');
    if (langZh) langZh.addEventListener('click', function () { saveConfig({ language: 'chinese' }); });
    if (langEn) langEn.addEventListener('click', function () { saveConfig({ language: 'english' }); });

    document.getElementById('btn-new-folder').addEventListener('click', function () {
      closeSidebar();
      showPrompt(t('newFolder'), '', function (name) {
        if (!name) return;
        var path = currentPath ? currentPath + '/' + name : name;
        apiMkdir(path).then(function () {
          navigateTo(currentPath);
          showSnackbar(t('folderCreated'));
        }).catch(function () {
          showSnackbar(t('createFail'), true);
        });
      });
    });

    document.getElementById('btn-upload-sidebar').addEventListener('click', function () {
      closeSidebar();
      uploadInput.click();
    });
    var btnNewFolderMobile = document.getElementById('btn-new-folder-mobile');
    if (btnNewFolderMobile) btnNewFolderMobile.addEventListener('click', function () { document.getElementById('btn-new-folder').click(); });
    var btnUploadMobile = document.getElementById('btn-upload-mobile');
    if (btnUploadMobile) btnUploadMobile.addEventListener('click', function () { document.getElementById('btn-upload-sidebar').click(); });
    ['download', 'copy', 'cut', 'paste', 'rename', 'delete'].forEach(function (id) {
      var bottom = document.getElementById('act-' + id + '-bottom');
      var main = document.getElementById('act-' + id);
      if (bottom && main) bottom.addEventListener('click', function () { main.click(); });
    });

    uploadInput.addEventListener('change', function () {
      addFiles(this.files);
      this.value = '';
    });

    document.getElementById('btn-start-upload').addEventListener('click', runUpload);
    document.getElementById('btn-cancel-upload').addEventListener('click', function () {
      if (currentUploadXhr) {
        currentUploadXhr.abort();
        currentUploadXhr = null;
        uploadCancelled = true;
      }
    });

    document.getElementById('sort-name').addEventListener('click', function () { applySort('name'); });
    document.getElementById('sort-size').addEventListener('click', function () { applySort('size'); });
    document.getElementById('sort-mtime').addEventListener('click', function () { applySort('mtime'); });

    function updateSearchClearVisibility() {
      var clearBtn = document.getElementById('search-clear');
      if (clearBtn) clearBtn.style.display = searchInput && searchInput.value.trim() ? 'block' : 'none';
    }
    if (searchInput) {
      searchInput.addEventListener('input', function () {
        updateSearchClearVisibility();
        clearTimeout(searchDebounceTimer);
        searchDebounceTimer = setTimeout(function () {
          searchQuery = searchInput.value;
          renderFiles(applyFilterAndSort(currentDirRawList));
        }, 300);
      });
    }
    var searchClear = document.getElementById('search-clear');
    if (searchClear) searchClear.addEventListener('click', clearSearch);
    var searchBannerClear = document.getElementById('search-result-banner');
    if (searchBannerClear) {
      var clearBtn = searchBannerClear.querySelector('.search-result-banner-clear');
      if (clearBtn) clearBtn.addEventListener('click', clearSearch);
    }
    function clearSearch() {
      if (searchInput) searchInput.value = '';
      searchQuery = '';
      updateSearchClearVisibility();
      if (searchInput) searchInput.focus();
      renderFiles(applyFilterAndSort(currentDirRawList));
    }

    document.getElementById('act-download').addEventListener('click', function () {
      if (!selectedPath || selectedIsDir) return;
      doDownload(selectedPath, selectedPath.split('/').pop());
    });

    var previewClose = document.getElementById('preview-close');
    if (previewClose) previewClose.addEventListener('click', hidePreview);
    var previewDownload = document.getElementById('preview-download');
    if (previewDownload) {
      previewDownload.addEventListener('click', function () {
        if (previewCurrentPath) doDownload(previewCurrentPath, previewCurrentName);
      });
    }
    if (previewText) {
      previewText.addEventListener('input', function () {
        if (!previewIsTextMode) return;
        var downloadBtn = document.getElementById('preview-download');
        if (downloadBtn) downloadBtn.disabled = (previewText.value !== previewTextOriginalContent);
      });
    }
    if (previewSaveBtn) {
      previewSaveBtn.addEventListener('click', function () {
        if (!previewCurrentPath || !previewIsTextMode || !previewText) return;
        previewSaveBtn.disabled = true;
        saveTextViaUpload(previewCurrentPath, previewCurrentName, previewText.value)
          .then(function () {
            previewTextOriginalContent = previewText.value;
            var downloadBtn = document.getElementById('preview-download');
            if (downloadBtn) downloadBtn.disabled = false;
            showSnackbar(t('saveSuccess'));
          })
          .catch(function (err) {
            showSnackbar(err && err.message ? err.message : t('saveFail'), true);
          })
          .finally(function () {
            previewSaveBtn.disabled = false;
          });
      });
    }

    document.getElementById('act-delete').addEventListener('click', function () {
      if (!selectedPath) return;
      showConfirm(t('delete'), t('deleteConfirm') + '\n' + selectedPath, function () {
        apiDelete(selectedPath).then(function () {
          selectedPath = null;
          navigateTo(currentPath);
          showSnackbar(t('deleted'));
        }).catch(function () {
          showSnackbar(t('deleteFail'), true);
        });
      });
    });

    document.getElementById('act-rename').addEventListener('click', function () {
      if (!selectedPath) return;
      var base = parentPath(selectedPath);
      var curName = selectedPath.split('/').pop();
      showPrompt(t('rename'), curName, function (name) {
        if (!name) return;
        var to = base ? base + '/' + name : name;
        apiRename(selectedPath, to).then(function () {
          selectedPath = to;
          navigateTo(currentPath);
          showSnackbar(t('renamed'));
        }).catch(function () {
          showSnackbar(t('renameFail'), true);
        });
      });
    });

    document.getElementById('act-copy').addEventListener('click', function () {
      if (!selectedPath) return;
      clipboard = { path: selectedPath, mode: 'copy' };
      showSnackbar(t('copied'));
    });
    document.getElementById('act-cut').addEventListener('click', function () {
      if (!selectedPath) return;
      clipboard = { path: selectedPath, mode: 'cut' };
      showSnackbar(t('cutDone'));
    });
    document.getElementById('act-paste').addEventListener('click', function () {
      if (!clipboard) {
        showSnackbar(t('pastePrompt'), true);
        return;
      }
      var destDir = currentPath || '';
      fileOpInProgress = true;
      fileOpMode = clipboard.mode;
      updateActionBar();
      showSnackbar(fileOpMode === 'copy' ? t('copying') : t('moving'));
      function done() {
        fileOpInProgress = false;
        fileOpMode = '';
        updateActionBar();
      }
      if (clipboard.mode === 'copy') {
        apiCopy(clipboard.path, destDir).then(function () {
          navigateTo(currentPath);
          showSnackbar(t('copyDone'));
        }).catch(function () {
          showSnackbar(t('copyFail'), true);
        }).finally(done);
      } else {
        apiMove(clipboard.path, destDir).then(function () {
          clipboard = null;
          navigateTo(currentPath);
          showSnackbar(t('moveDone'));
        }).catch(function () {
          showSnackbar(t('moveFail'), true);
        }).finally(done);
      }
    });

    var linkHelp = document.getElementById('link-help');
    if (linkHelp) linkHelp.addEventListener('click', function (e) { e.preventDefault(); showSnackbar(t('helpTip')); });

    function rejectDrag(e) {
      e.preventDefault();
      e.stopPropagation();
    }
    var sidebarEl = document.querySelector('.sidebar');
    if (sidebarEl) {
      sidebarEl.addEventListener('dragover', rejectDrag);
      sidebarEl.addEventListener('drop', rejectDrag);
    }
    var topBarEl = document.querySelector('.top-bar');
    if (topBarEl) {
      topBarEl.addEventListener('dragover', rejectDrag);
      topBarEl.addEventListener('drop', rejectDrag);
    }
    var content = document.querySelector('.content');
    if (content) {
      content.addEventListener('dragover', function (e) { e.preventDefault(); e.stopPropagation(); });
      content.addEventListener('drop', function (e) {
        e.preventDefault();
        e.stopPropagation();
        if (e.dataTransfer && e.dataTransfer.files && e.dataTransfer.files.length) addFiles(e.dataTransfer.files);
      });
    }
  }

  function updateSearchPlaceholder() {
    if (!searchInput) return;
    searchInput.placeholder = window.innerWidth <= 768 ? '' : t('searchPlaceholder');
  }

  function main() {
    initEvents();
    loadConfig().then(function () {
      updateSearchPlaceholder();
      window.addEventListener('resize', updateSearchPlaceholder);
      document.querySelectorAll('.th-sort').forEach(function (btn) {
        var isActive = btn.getAttribute('data-sort') === sortBy;
        btn.classList.toggle('active', isActive);
        var arrow = btn.querySelector('.th-sort-arrow');
        if (arrow) arrow.textContent = isActive ? (sortOrder === 'asc' ? ' ↑' : ' ↓') : '';
      });
      updateActionBar();
      updateSidebarActive();
      var initialPath = getInitialPathFromUrl();
      var built = buildHistoryFromPath(initialPath);
      navigateTo(initialPath, { replaceState: true, historyList: built.list, historyIndex: built.index });
    });
  }

  window.addEventListener('load', main);
})();
