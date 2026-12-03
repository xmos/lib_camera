@Library('xmos_jenkins_shared_library@v0.43.1') _

def runningOn(machine) {
  println "Stage running on:"
  println machine
}

getApproval()
pipeline {
  agent none
  environment {
    REPO = 'lib_camera'
    REPO_NAME = "lib_camera"
  } // environment
  parameters {
    string(
      name: 'TOOLS_VERSION',
      defaultValue: '15.3.1',
      description: 'The XTC tools version'
    )
    string(
      name: 'XMOSDOC_VERSION',
      defaultValue: 'v7.3.0',
      description: 'The xmosdoc version'
    )
    string(
      name: 'INFR_APPS_VERSION',
      defaultValue: 'v3.1.1',
      description: 'The infr_apps version'
    )
  } // parameters
  options {
    skipDefaultCheckout()
    timestamps()
    buildDiscarder(xmosDiscardBuildSettings(onlyArtifacts=false))
  } // options

  stages{
  stage('CI') {
    parallel {
      stage ('Build & Test') {
        agent {label 'xcore.ai'}
        post {cleanup {xcoreCleanSandbox()}}
        stages {
          stage('Checkout') {
            steps {
              runningOn(env.NODE_NAME)
              dir(REPO)
              {
                checkoutScmShallow()
                createVenv(reqFile: "requirements.txt")
              }
            } // steps
          } // Checkout

          stage('Tests build') {
            steps{
              dir("${REPO}/tests") {
                withVenv {
                  xcoreBuild()
                }
              }
            }
          } // Tests build

          stage('Unit tests') {
            steps {
              dir("${REPO}/tests/unit") {
                withTools(params.TOOLS_VERSION) {
                  sh 'xsim bin/unit.xe'
                }
              }
            }
          } // Unit tests

          stage('ISP tests') {
            steps {
              dir("${REPO}/tests/isp") {
                withVenv {
                  withTools(params.TOOLS_VERSION) {
                    sh 'pytest -n auto'
                  } // withTools
                  archiveArtifacts artifacts: "test_results.csv"
                  archiveArtifacts artifacts: "imgs/images.zip"
                }
              }
            }
          } // ISP tests
        } // stages
      } // Build & Test

      stage('Docs and lib checks') {
        agent {label 'documentation'}
        post {cleanup {xcoreCleanSandbox()}}
        stages {
          stage('Checkout') {
            steps {
              runningOn(env.NODE_NAME)
              dir(REPO) {
                checkoutScmShallow()
                createVenv(reqFile: "requirements.txt")
              }
            }
          } // Checkout

          stage('Examples build') {
            steps {
              dir("${REPO}/examples") {
                withVenv {
                  xcoreBuild()
                }
              }
            }
          } // Examples build

          stage('Repo checks') { // after a build, so the dependencies are fetched
            steps {
              warnError("Repo checks failed") {
                dir(REPO) {
                  withVenv {
                    runRepoChecks("${WORKSPACE}/${REPO}")
                  }
                }
              }
            }
          } // Repo checks

          stage('Doc build') {
            steps {
              dir(REPO) {
                withVenv {
                  buildDocs()
                }
              }
            }
          } // Doc build

          stage('Archive sandbox') {
            steps {
              archiveSandbox(REPO_NAME)
            }
          } // Archive sandbox
        } // stages
      } // Docs and lib checks

    } // parallel
  } // CI

  stage('🚀 Release') {
    when {
      expression {triggerRelease.isReleasable() }
    }
    steps {
      triggerRelease()
    }
  } // Release

  } // stages
  
} // pipeline
